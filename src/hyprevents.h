#pragma once

#include <QLocalSocket>
#include <QObject>
#include <QTimer>

// Listens on Hyprland's event socket (socket2) and reports each event, such
// as "monitoraddedv2" with "1,HDMI-A-1,Sony TV", reconnecting if it drops.
class HyprEvents : public QObject {
    Q_OBJECT

public:
    explicit HyprEvents(QObject *parent = nullptr);
    bool available() const { return !m_path.isEmpty(); }

signals:
    void received(const QString &name, const QString &data);

private:
    void connectSocket();
    void readLines();

    QString m_path;
    QLocalSocket m_socket;
    QTimer m_retry;
    QByteArray m_buffer;
};
