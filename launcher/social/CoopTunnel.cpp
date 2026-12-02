#include "CoopTunnel.h"

#include "Application.h"
#include "SocialClient.h"
#include "minecraft/auth/AccountData.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QtEndian>

namespace {
constexpr quint8 kFrameOpen = 0x01;
constexpr quint8 kFrameData = 0x02;
constexpr quint8 kFrameClose = 0x03;
} // namespace

CoopTunnelHost::CoopTunnelHost(SocialClient *social, QObject *parent)
    : QObject(parent), m_social(social) {
  connect(&m_ws, &QWebSocket::connected, this, &CoopTunnelHost::onWsConnected);
  connect(&m_ws, &QWebSocket::disconnected, this,
          &CoopTunnelHost::onWsDisconnected);
  connect(&m_ws, &QWebSocket::binaryMessageReceived, this,
          &CoopTunnelHost::onWsBinaryMessage);
}

CoopTunnelHost::~CoopTunnelHost() { stop(); }

void CoopTunnelHost::start(quint16 localLanPort, const QString &instanceName,
                           const QString &mcVersion, int maxPlayers) {
  if (!m_social || !m_social->hasCredentials() || !APPLICATION) {
    emit errorOccurred(tr("Please log in to an Oracle account first."));
    return;
  }
  if (localLanPort == 0) {
    emit errorOccurred(tr("Invalid LAN port."));
    return;
  }

  stop();
  m_lanPort = localLanPort;
  m_instanceName = instanceName;
  m_mcVersion = mcVersion;

  QUrl url(SocialClient::baseApiUrl() + "/api/coop/rooms");
  if (!AccountData::isSecureSyncUrl(url)) {
    emit errorOccurred(tr("Refusing insecure non-HTTPS relay URL."));
    return;
  }

  QNetworkRequest req(url);
  req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
  req.setRawHeader("Authorization",
                   QString("Bearer %1").arg(m_social->accessToken()).toUtf8());

  QJsonObject body;
  body["instance_name"] = instanceName;
  body["mc_version"] = mcVersion;
  body["max_players"] = maxPlayers;

  QNetworkReply *reply = APPLICATION->network()->post(
      req, QJsonDocument(body).toJson(QJsonDocument::Compact));
  connect(reply, &QNetworkReply::finished, this, [this, reply]() {
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError) {
      emit errorOccurred(tr("Failed to create Co-op room: %1")
                             .arg(reply->errorString()));
      return;
    }
    QJsonObject root = QJsonDocument::fromJson(reply->readAll()).object();
    m_roomId = root.value("room_id").toString();
    if (m_roomId.isEmpty()) {
      emit errorOccurred(tr("Invalid room response from relay server."));
      return;
    }

    QUrl wsUrl(SocialClient::baseApiUrl() + "/api/coop/tunnel/" + m_roomId +
               "?role=host");
    wsUrl.setScheme(wsUrl.scheme() == "https" ? "wss" : "ws");

    QNetworkRequest wsReq(wsUrl);
    wsReq.setRawHeader(
        "Authorization",
        QString("Bearer %1").arg(m_social->accessToken()).toUtf8());
    m_ws.open(wsReq);
  });
}

void CoopTunnelHost::stop() {
  for (auto it = m_streams.begin(); it != m_streams.end(); ++it) {
    if (it.value()) {
      it.value()->disconnect();
      it.value()->close();
      it.value()->deleteLater();
    }
  }
  m_streams.clear();

  if (m_ws.state() != QAbstractSocket::UnconnectedState) {
    m_ws.close();
  }

  if (!m_roomId.isEmpty() && m_social && m_social->hasCredentials() &&
      APPLICATION) {
    QUrl url(SocialClient::baseApiUrl() + "/api/coop/rooms/" + m_roomId);
    QNetworkRequest req(url);
    req.setRawHeader("Authorization",
                     QString("Bearer %1").arg(m_social->accessToken()).toUtf8());
    QNetworkReply *r = APPLICATION->network()->deleteResource(req);
    connect(r, &QNetworkReply::finished, r, &QNetworkReply::deleteLater);
    m_social->updatePresence("online");
  }

  bool wasActive = !m_roomId.isEmpty();
  m_roomId.clear();
  if (wasActive) {
    emit guestCountChanged(0);
    emit stopped();
  }
}

void CoopTunnelHost::onWsConnected() {
  if (m_social) {
    m_social->updatePresence("playing", m_instanceName, m_mcVersion, m_roomId);
  }
  emit started(m_roomId);
}

void CoopTunnelHost::onWsDisconnected() {
  if (!m_roomId.isEmpty()) {
    stop();
  }
}

void CoopTunnelHost::sendFrame(quint8 kind, quint32 streamId,
                               const QByteArray &payload) {
  if (m_ws.state() != QAbstractSocket::ConnectedState) {
    return;
  }
  QByteArray frame;
  frame.resize(5 + payload.size());
  frame[0] = static_cast<char>(kind);
  qToBigEndian(streamId, reinterpret_cast<uchar *>(frame.data() + 1));
  if (!payload.isEmpty()) {
    memcpy(frame.data() + 5, payload.constData(),
           static_cast<size_t>(payload.size()));
  }
  m_ws.sendBinaryMessage(frame);
}

void CoopTunnelHost::closeStream(quint32 streamId, bool notifyServer) {
  auto it = m_streams.find(streamId);
  if (it != m_streams.end()) {
    QTcpSocket *sock = it.value();
    m_streams.erase(it);
    if (sock) {
      sock->disconnect();
      sock->close();
      sock->deleteLater();
    }
    emit guestCountChanged(m_streams.size());
  }
  if (notifyServer) {
    sendFrame(kFrameClose, streamId);
  }
}

void CoopTunnelHost::onWsBinaryMessage(const QByteArray &frame) {
  if (frame.size() < 5) {
    return;
  }
  quint8 kind = static_cast<quint8>(frame[0]);
  quint32 streamId =
      qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(frame.constData() + 1));
  QByteArray payload = frame.mid(5);

  if (kind == kFrameOpen) {
    closeStream(streamId, false);
    auto *sock = new QTcpSocket(this);
    m_streams.insert(streamId, sock);
    emit guestCountChanged(m_streams.size());

    connect(sock, &QTcpSocket::readyRead, this, [this, streamId, sock]() {
      while (sock->bytesAvailable() > 0) {
        QByteArray chunk = sock->read(32768);
        if (!chunk.isEmpty()) {
          sendFrame(kFrameData, streamId, chunk);
        }
      }
    });
    connect(sock, &QTcpSocket::disconnected, this,
            [this, streamId]() { closeStream(streamId, true); });
    connect(sock, &QTcpSocket::errorOccurred, this,
            [this, streamId](QAbstractSocket::SocketError) {
              closeStream(streamId, true);
            });
    sock->connectToHost(QHostAddress::LocalHost, m_lanPort);
  } else if (kind == kFrameData) {
    if (QTcpSocket *sock = m_streams.value(streamId, nullptr)) {
      sock->write(payload);
    }
  } else if (kind == kFrameClose) {
    closeStream(streamId, false);
  }
}

// --- CoopTunnelClient ---

CoopTunnelClient::CoopTunnelClient(SocialClient *social, QObject *parent)
    : QObject(parent), m_social(social) {
  connect(&m_server, &QTcpServer::newConnection, this,
          &CoopTunnelClient::onNewConnection);
}

CoopTunnelClient::~CoopTunnelClient() { stop(); }

bool CoopTunnelClient::start(const QString &roomId) {
  if (!m_social || !m_social->hasCredentials()) {
    emit errorOccurred(tr("Please log in to an Oracle account first."));
    return false;
  }
  stop();
  m_roomId = roomId;
  if (!m_server.listen(QHostAddress::LocalHost, 0)) {
    emit errorOccurred(
        tr("Failed to bind local tunnel port: %1").arg(m_server.errorString()));
    m_roomId.clear();
    return false;
  }
  emit ready(localAddress());
  return true;
}

void CoopTunnelClient::stop() {
  bool wasListening = m_server.isListening();
  m_server.close();
  m_roomId.clear();
  if (wasListening) {
    emit stopped();
  }
}

void CoopTunnelClient::onNewConnection() {
  while (m_server.hasPendingConnections()) {
    QTcpSocket *tcp = m_server.nextPendingConnection();
    if (!tcp || m_roomId.isEmpty() || !m_social) {
      if (tcp)
        tcp->deleteLater();
      continue;
    }

    auto *ws = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    auto *pendingBuf = new QByteArray();

    QUrl wsUrl(SocialClient::baseApiUrl() + "/api/coop/tunnel/" + m_roomId +
               "?role=guest");
    wsUrl.setScheme(wsUrl.scheme() == "https" ? "wss" : "ws");

    QNetworkRequest wsReq(wsUrl);
    wsReq.setRawHeader(
        "Authorization",
        QString("Bearer %1").arg(m_social->accessToken()).toUtf8());

    connect(ws, &QWebSocket::connected, this, [ws, tcp, pendingBuf]() {
      if (!pendingBuf->isEmpty()) {
        ws->sendBinaryMessage(*pendingBuf);
        pendingBuf->clear();
      }
      Q_UNUSED(tcp);
    });

    connect(tcp, &QTcpSocket::readyRead, this, [ws, tcp, pendingBuf]() {
      QByteArray data = tcp->readAll();
      if (data.isEmpty())
        return;
      if (ws->state() == QAbstractSocket::ConnectedState) {
        // Send in <= 32 KiB chunks
        for (int off = 0; off < data.size(); off += 32768) {
          ws->sendBinaryMessage(data.mid(off, 32768));
        }
      } else {
        pendingBuf->append(data);
      }
    });

    connect(ws, &QWebSocket::binaryMessageReceived, this,
            [tcp](const QByteArray &data) {
              if (tcp->state() == QAbstractSocket::ConnectedState) {
                tcp->write(data);
              }
            });

    auto cleanup = [ws, tcp, pendingBuf]() {
      if (tcp->state() != QAbstractSocket::UnconnectedState)
        tcp->close();
      if (ws->state() != QAbstractSocket::UnconnectedState)
        ws->close();
      tcp->deleteLater();
      ws->deleteLater();
      delete pendingBuf;
    };

    connect(tcp, &QTcpSocket::disconnected, this, cleanup);
    connect(ws, &QWebSocket::disconnected, this, cleanup);
    ws->open(wsReq);
  }
}
