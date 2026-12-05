#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QList>
#include <QPair>
#include <QPointer>
#include <QString>
#include <QWidget>

class QThread;
class FileParser;
class QLineEdit;
class QPushButton;
class QProgressBar;
class QLabel;
class QPlainTextEdit;

class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

signals:
    void startParsing(const QString &path);

private slots:
    void browseFile();
    void generateSample();
    void startTask();
    void cancelTask();
    void showSnapshot();
    void onProgress(int percent);
    void onFinished(int totalWords, int uniqueWords, qint64 elapsedMs);
    void onError(const QString &message);
    void onCancelled();

private:
    void setupUi();
    void setupThread();
    void shutdownThread();
    void setBusy(bool busy);
    void log(const QString &line);
    void showTop(const QList<QPair<QString, int>> &top, const QString &title);

    QThread *m_thread = nullptr;
    QPointer<FileParser> m_parser;
    QLineEdit *m_pathEdit = nullptr;
    QLineEdit *m_probeEdit = nullptr;
    QPushButton *m_browseBtn = nullptr;
    QPushButton *m_genBtn = nullptr;
    QPushButton *m_startBtn = nullptr;
    QPushButton *m_cancelBtn = nullptr;
    QPushButton *m_snapshotBtn = nullptr;
    QProgressBar *m_progress = nullptr;
    QLabel *m_status = nullptr;
    QPlainTextEdit *m_result = nullptr;
    QPlainTextEdit *m_log = nullptr;
    bool m_running = false;
};

#endif
