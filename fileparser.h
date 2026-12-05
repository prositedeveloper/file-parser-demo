#ifndef FILEPARSER_H
#define FILEPARSER_H

#include <QHash>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QPair>
#include <QString>

class FileParser : public QObject
{
    Q_OBJECT

public:
    explicit FileParser(QObject *parent = nullptr);

public slots:
    void parse(const QString &path);

signals:
    void progressChanged(int percent);
    void finished(int totalWords, int uniqueWords, qint64 elapsedMs);
    void errorOccurred(const QString &message);
    void cancelled();

public:
    void cancel();
    QList<QPair<QString, int>> topWords(int limit) const;

private:
    mutable QMutex m_mutex;
    QHash<QString, int> m_counts;
    bool m_cancelRequested = false;
};

#endif
