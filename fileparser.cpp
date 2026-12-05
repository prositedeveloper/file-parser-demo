#include "fileparser.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QThread>

#include <algorithm>

FileParser::FileParser(QObject *parent)
    : QObject(parent)
{
    qDebug() << "[WORKER] FileParser создан в потоке" << QThread::currentThread();
}

void FileParser::cancel()
{
    QMutexLocker locker(&m_mutex);
    m_cancelRequested = true;
    qDebug() << "[WORKER] флаг отмены выставлен из потока"
             << QThread::currentThread();
}

QList<QPair<QString, int>> FileParser::topWords(int limit) const
{
    QList<QPair<QString, int>> snapshot;
    {
        QMutexLocker locker(&m_mutex);
        snapshot.reserve(m_counts.size());
        for (auto it = m_counts.cbegin(); it != m_counts.cend(); ++it)
            snapshot.append(qMakePair(it.key(), it.value()));
    }

    std::sort(snapshot.begin(), snapshot.end(),
              [](const auto &a, const auto &b) { return a.second > b.second; });
    if (snapshot.size() > limit)
        snapshot.resize(limit);
    return snapshot;
}

void FileParser::parse(const QString &path)
{
    qDebug() << "[WORKER] parse() выполняется в потоке"
             << QThread::currentThread() << "| файл:" << path;

    {
        QMutexLocker locker(&m_mutex);
        m_counts.clear();
        m_cancelRequested = false;
    }

    const QFileInfo info(path);
    if (!info.exists()) {
        emit errorOccurred(QStringLiteral("Файл не найден: %1").arg(path));
        return;
    }
    if (!info.isFile()) {
        emit errorOccurred(QStringLiteral("Указанный путь не является файлом: %1").arg(path));
        return;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        emit errorOccurred(QStringLiteral("Не удалось открыть файл (%1): %2")
                               .arg(path, file.errorString()));
        return;
    }

    const qint64 total = file.size();
    if (total == 0) {
        emit errorOccurred(QStringLiteral("Файл пуст: %1").arg(path));
        return;
    }

    QElapsedTimer timer;
    timer.start();

    static const QRegularExpression wordRe(QStringLiteral("[\\p{L}\\p{N}]+"));
    QHash<QString, int> local;
    qint64 readBytes = 0;
    int totalWords = 0;
    int lastPercent = -1;
    int lineCounter = 0;

    while (!file.atEnd()) {
        const QByteArray line = file.readLine();
        if (line.isEmpty())
            break;

        readBytes += line.size();
        const QString text = QString::fromUtf8(line).toLower();
        auto match = wordRe.globalMatch(text);
        while (match.hasNext()) {
            ++local[match.next().captured(0)];
            ++totalWords;
        }

        bool stopRequested = false;
        if (++lineCounter % 512 == 0) {
            QMutexLocker locker(&m_mutex);
            for (auto it = local.cbegin(); it != local.cend(); ++it)
                m_counts[it.key()] += it.value();
            local.clear();
            stopRequested = m_cancelRequested;
        }
        if (stopRequested) {
            qDebug() << "[WORKER] отмена на" << lastPercent << "%";
            emit cancelled();
            return;
        }

        const int percent = static_cast<int>(readBytes * 100 / total);
        if (percent != lastPercent) {
            lastPercent = percent;
            emit progressChanged(percent);
        }
    }

    int unique = 0;
    {
        QMutexLocker locker(&m_mutex);
        for (auto it = local.cbegin(); it != local.cend(); ++it)
            m_counts[it.key()] += it.value();
        unique = m_counts.size();
    }

    qDebug() << "[WORKER] готово: слов" << totalWords
             << ", уникальных" << unique << ", мс" << timer.elapsed();
    emit progressChanged(100);
    emit finished(totalWords, unique, timer.elapsed());
}
