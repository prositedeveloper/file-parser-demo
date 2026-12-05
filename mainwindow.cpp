#include "mainwindow.h"

#include "fileparser.h"

#include <QCloseEvent>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextStream>
#include <QThread>
#include <QVBoxLayout>

#include <QtConcurrent/QtConcurrentRun>

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setupUi();
    setupThread();
    setBusy(false);
    log(QStringLiteral("[GUI] GUI-поток: %1")
            .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16));
}

MainWindow::~MainWindow()
{
    shutdownThread();
    qDebug() << "[GUI] MainWindow уничтожено";
}

void MainWindow::setupUi()
{
    setWindowTitle(QStringLiteral("Парсер файла в отдельном потоке - QThread"));
    resize(760, 640);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(8);

    auto *pathRow = new QHBoxLayout();
    m_pathEdit = new QLineEdit(this);
    m_pathEdit->setPlaceholderText(QStringLiteral("Путь к текстовому файлу (>10 МБ)"));
    m_browseBtn = new QPushButton(QStringLiteral("Обзор..."), this);
    m_genBtn = new QPushButton(QStringLiteral("Создать тестовый файл (~13 МБ)"), this);
    pathRow->addWidget(m_pathEdit, 1);
    pathRow->addWidget(m_browseBtn);
    pathRow->addWidget(m_genBtn);
    root->addLayout(pathRow);

    auto *buttonRow = new QHBoxLayout();
    m_startBtn = new QPushButton(QStringLiteral("Старт"), this);
    m_cancelBtn = new QPushButton(QStringLiteral("Отмена"), this);
    m_snapshotBtn = new QPushButton(QStringLiteral("Снимок топ-слов (QMutex)"), this);
    buttonRow->addWidget(m_startBtn);
    buttonRow->addWidget(m_cancelBtn);
    buttonRow->addWidget(m_snapshotBtn);
    buttonRow->addStretch();
    root->addLayout(buttonRow);

    m_progress = new QProgressBar(this);
    m_progress->setRange(0, 100);
    root->addWidget(m_progress);

    m_probeEdit = new QLineEdit(this);
    m_probeEdit->setPlaceholderText(
        QStringLiteral("Печатайте здесь во время парсинга - интерфейс не замерзает"));
    root->addWidget(m_probeEdit);

    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    root->addWidget(m_status);

    m_result = new QPlainTextEdit(this);
    m_result->setReadOnly(true);
    m_result->setPlaceholderText(QStringLiteral("Топ слов появится здесь"));
    root->addWidget(m_result, 1);

    m_log = new QPlainTextEdit(this);
    m_log->setReadOnly(true);
    root->addWidget(m_log, 1);

    connect(m_browseBtn, &QPushButton::clicked, this, &MainWindow::browseFile);
    connect(m_genBtn, &QPushButton::clicked, this, &MainWindow::generateSample);
    connect(m_startBtn, &QPushButton::clicked, this, &MainWindow::startTask);
    connect(m_cancelBtn, &QPushButton::clicked, this, &MainWindow::cancelTask);
    connect(m_snapshotBtn, &QPushButton::clicked, this, &MainWindow::showSnapshot);
}

void MainWindow::setupThread()
{
    m_thread = new QThread(this);
    m_parser = new FileParser();
    m_parser->moveToThread(m_thread);

    connect(m_thread, &QThread::finished, m_parser.data(), &QObject::deleteLater);
    connect(this, &MainWindow::startParsing, m_parser.data(), &FileParser::parse);
    connect(m_parser.data(), &FileParser::progressChanged,
            this, &MainWindow::onProgress, Qt::QueuedConnection);
    connect(m_parser.data(), &FileParser::finished,
            this, &MainWindow::onFinished, Qt::QueuedConnection);
    connect(m_parser.data(), &FileParser::errorOccurred,
            this, &MainWindow::onError, Qt::QueuedConnection);
    connect(m_parser.data(), &FileParser::cancelled,
            this, &MainWindow::onCancelled, Qt::QueuedConnection);

    m_thread->start();
    qDebug() << "[GUI] рабочий поток запущен:" << m_thread;
}

void MainWindow::shutdownThread()
{
    if (!m_thread)
        return;
    if (m_thread->isRunning()) {
        log(QStringLiteral("[SHUTDOWN] cancel -> quit -> wait"));
        if (!m_parser.isNull())
            m_parser->cancel();
        m_thread->quit();
        if (!m_thread->wait(5000)) {
            qWarning() << "[SHUTDOWN] wait истек, применяем terminate";
            m_thread->terminate();
            m_thread->wait();
        }
    }
    m_thread = nullptr;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    shutdownThread();
    event->accept();
}

void MainWindow::log(const QString &line)
{
    if (m_log)
        m_log->appendPlainText(line);
    qDebug().noquote() << line;
}

void MainWindow::setBusy(bool busy)
{
    m_running = busy;
    m_startBtn->setEnabled(!busy);
    m_browseBtn->setEnabled(!busy);
    m_genBtn->setEnabled(!busy);
    m_cancelBtn->setEnabled(busy);
    m_snapshotBtn->setEnabled(busy);
}

void MainWindow::showTop(const QList<QPair<QString, int>> &top, const QString &title)
{
    QString text = title + QStringLiteral("\n");
    for (const auto &pair : top)
        text += QStringLiteral("%1 - %2\n").arg(pair.first).arg(pair.second);
    m_result->setPlainText(text);
}

void MainWindow::browseFile()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Выберите текстовый файл"), QString(),
        QStringLiteral("Текст/логи (*.txt *.log *.csv);;Все файлы (*)"));
    if (!path.isEmpty())
        m_pathEdit->setText(path);
}

void MainWindow::generateSample()
{
    const QString path =
        QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
            .filePath(QStringLiteral("sample_big.txt"));
    m_pathEdit->setText(path);
    m_genBtn->setEnabled(false);
    log(QStringLiteral("[GEN] генерация файла через QtConcurrent::run..."));

    auto *watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher] {
        log(watcher->result());
        watcher->deleteLater();
        m_genBtn->setEnabled(!m_running);
    });

    watcher->setFuture(QtConcurrent::run([path]() -> QString {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
            return QStringLiteral("[GEN] ошибка: %1").arg(file.errorString());

        QTextStream out(&file);
        static const char *words[] =
            {"alpha", "beta", "gamma", "delta", "omega", "sigma", "kappa", "lambda"};
        for (int i = 0; i < 300000; ++i) {
            out << i << ' ' << words[i % 8] << ' ' << words[(i * 7) % 8]
                << ' ' << words[(i * 3) % 8] << " log line sample text\n";
        }
        out.flush();
        return QStringLiteral("[GEN] готово: %1 (%2 МБ)")
            .arg(path)
            .arg(file.size() / 1024.0 / 1024.0, 0, 'f', 1);
    }));
}

void MainWindow::startTask()
{
    if (m_running || m_parser.isNull())
        return;

    const QString path = m_pathEdit->text().trimmed();
    if (path.isEmpty()) {
        log(QStringLiteral("[GUI] укажите файл или создайте тестовый"));
        return;
    }

    setBusy(true);
    m_progress->setValue(0);
    m_result->clear();
    log(QStringLiteral("[GUI] старт задачи сигналом (queued в рабочий поток)"));
    emit startParsing(path);
}

void MainWindow::cancelTask()
{
    if (m_parser.isNull())
        return;
    m_parser->cancel();
    log(QStringLiteral("[GUI] запрошена отмена"));
}

void MainWindow::showSnapshot()
{
    if (m_parser.isNull())
        return;
    showTop(m_parser->topWords(10),
            QStringLiteral("Снимок во время парсинга (QMutex, топ-10):"));
    log(QStringLiteral("[GUI] снимок словаря получен под мьютексом"));
}

void MainWindow::onProgress(int percent)
{
    m_progress->setValue(percent);
    m_status->setText(QStringLiteral("Парсинг: %1%").arg(percent));
    qDebug() << "[GUI] progress" << percent << "в потоке" << QThread::currentThread();
}

void MainWindow::onFinished(int totalWords, int uniqueWords, qint64 elapsedMs)
{
    setBusy(false);
    m_progress->setValue(100);
    if (!m_parser.isNull())
        showTop(m_parser->topWords(20), QStringLiteral("Итог (топ-20):"));
    const QString message = QStringLiteral("Готово: слов %1, уникальных %2, время %3 мс")
                                .arg(totalWords)
                                .arg(uniqueWords)
                                .arg(elapsedMs);
    m_status->setText(message);
    log(QStringLiteral("[GUI] %1").arg(message));
}

void MainWindow::onError(const QString &message)
{
    setBusy(false);
    m_progress->setValue(0);
    m_status->setText(QStringLiteral("Ошибка: %1").arg(message));
    log(QStringLiteral("[GUI] ошибка: %1").arg(message));
    QMessageBox::warning(this, QStringLiteral("Ошибка файла"), message);
}

void MainWindow::onCancelled()
{
    setBusy(false);
    m_status->setText(QStringLiteral("Отменено пользователем"));
    log(QStringLiteral("[GUI] задача отменена, интерфейс свободен"));
}
