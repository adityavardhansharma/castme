#include "hyprevents.h"

#include <QDir>

#include <unistd.h>

HyprEvents::HyprEvents(QObject *parent) : QObject(parent) {
    const auto signature = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE");
    if (signature.isEmpty())
        return;
    auto runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (runtime.isEmpty())
        runtime = QString("/run/user/%1").arg(getuid());
    m_path = runtime + "/hypr/" + signature + "/.socket2.sock";

    m_retry.setSingleShot(true);
    m_retry.setInterval(2000);
    connect(&m_retry, &QTimer::timeout, this, &HyprEvents::connectSocket);
    connect(&m_socket, &QLocalSocket::readyRead, this, &HyprEvents::readLines);
    connect(&m_socket, &QLocalSocket::disconnected, &m_retry, qOverload<>(&QTimer::start));
    connect(&m_socket, &QLocalSocket::errorOccurred, &m_retry, qOverload<>(&QTimer::start));
    connectSocket();
}

void HyprEvents::connectSocket() {
    m_buffer.clear();
    m_socket.abort();
    m_socket.connectToServer(m_path);
}

void HyprEvents::readLines() {
    m_buffer += m_socket.readAll();
    int newline;
    while ((newline = m_buffer.indexOf('\n')) >= 0) {
        const auto line = QString::fromUtf8(m_buffer.left(newline));
        m_buffer.remove(0, newline + 1);
        const int separator = line.indexOf(">>");
        if (separator > 0)
            emit received(line.left(separator), line.mid(separator + 2));
    }
}
