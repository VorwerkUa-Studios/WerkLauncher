#include "SocialClient.h"

#include "Application.h"
#include "minecraft/auth/AccountData.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

SocialClient::SocialClient(QObject *parent) : QObject(parent) {
  m_reconnectTimer.setSingleShot(true);
  m_reconnectTimer.setInterval(5000);
  connect(&m_reconnectTimer, &QTimer::timeout, this,
          &SocialClient::connectWebSocket);

  connect(&m_ws, &QWebSocket::connected, this, &SocialClient::onWsConnected);
  connect(&m_ws, &QWebSocket::disconnected, this,
          &SocialClient::onWsDisconnected);
  connect(&m_ws, &QWebSocket::textMessageReceived, this,
          &SocialClient::onWsTextMessage);
}

SocialClient::~SocialClient() { disconnectWebSocket(); }

QString SocialClient::baseApiUrl() {
  QString url;
  if (APPLICATION) {
    url = APPLICATION->settings()->get("GlobalSkinSyncUrl").toString().trimmed();
  }
  if (url.isEmpty()) {
    url = AccountData::defaultSyncUrl();
  }
  while (url.endsWith('/')) {
    url.chop(1);
  }
  if (url.endsWith("/api/yggdrasil")) {
    url.chop(14);
  }
  return url;
}

void SocialClient::setCredentials(const QString &accessToken,
                                  const QString &userId,
                                  const QString &username) {
  if (m_accessToken == accessToken && m_userId == userId) {
    return;
  }
  m_accessToken = accessToken;
  m_userId = userId;
  m_username = username;
  disconnectWebSocket();
  if (!m_accessToken.isEmpty() && m_accessToken != "0" &&
      m_accessToken != "offline_fallback_token") {
    connectWebSocket();
    refreshFriends();
  }
}

void SocialClient::clearCredentials() {
  m_accessToken.clear();
  m_userId.clear();
  m_username.clear();
  m_friends.clear();
  m_incoming.clear();
  m_outgoing.clear();
  disconnectWebSocket();
  emit friendsUpdated();
}

QNetworkRequest SocialClient::makeAuthedRequest(const QString &path) const {
  QUrl url(baseApiUrl() + path);
  QNetworkRequest req(url);
  req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
  req.setRawHeader("Authorization",
                   QString("Bearer %1").arg(m_accessToken).toUtf8());
  return req;
}

void SocialClient::connectWebSocket() {
  if (m_accessToken.isEmpty() || m_accessToken == "0" ||
      m_accessToken == "offline_fallback_token") {
    return;
  }
  if (m_ws.state() == QAbstractSocket::ConnectedState ||
      m_ws.state() == QAbstractSocket::ConnectingState) {
    return;
  }

  QUrl url(baseApiUrl() + "/api/social/ws");
  if (!AccountData::isSecureSyncUrl(url)) {
    return;
  }
  url.setScheme(url.scheme() == "https" ? "wss" : "ws");

  QNetworkRequest req(url);
  req.setRawHeader("Authorization",
                   QString("Bearer %1").arg(m_accessToken).toUtf8());
  m_ws.open(req);
}

void SocialClient::disconnectWebSocket() {
  m_reconnectTimer.stop();
  if (m_ws.state() != QAbstractSocket::UnconnectedState) {
    m_ws.close();
  }
  if (m_wsConnected) {
    m_wsConnected = false;
    emit connectionChanged(false);
  }
}

void SocialClient::onWsConnected() {
  m_wsConnected = true;
  m_reconnectTimer.stop();
  emit connectionChanged(true);
  updatePresence(m_lastStatus, m_lastInstance, m_lastMcVersion, m_lastCoopRoomId);
  refreshFriends();
}

void SocialClient::onWsDisconnected() {
  if (m_wsConnected) {
    m_wsConnected = false;
    emit connectionChanged(false);
  }
  if (!m_accessToken.isEmpty()) {
    m_reconnectTimer.start();
  }
}

void SocialClient::onWsTextMessage(const QString &message) {
  QJsonObject obj = QJsonDocument::fromJson(message.toUtf8()).object();
  const QString type = obj.value("type").toString();

  if (type == "presence_update") {
    const QString uid = obj.value("user_id").toString();
    for (auto &f : m_friends) {
      if (f.userId == uid) {
        f.online = obj.value("online").toBool(false);
        f.status = obj.value("status").toString("offline");
        f.instanceName = obj.value("instance_name").toString();
        f.mcVersion = obj.value("mc_version").toString();
        f.coopRoomId = obj.value("coop_room_id").toString();
        break;
      }
    }
    emit friendsUpdated();
  } else if (type == "friend_request") {
    emit friendRequestReceived(obj.value("user_id").toString(),
                               obj.value("username").toString());
    refreshFriends();
  } else if (type == "friend_update" || type == "friend_removed") {
    refreshFriends();
  } else if (type == "direct_message") {
    QJsonObject m = obj.value("message").toObject();
    SocialMessage msg;
    msg.id = m.value("id").toInteger();
    msg.senderId = m.value("sender_id").toString();
    msg.recipientId = m.value("recipient_id").toString();
    msg.body = m.value("body").toString();
    msg.msgType = m.value("msg_type").toString("text");
    msg.roomId = m.value("room_id").toString();
    msg.createdAt = m.value("created_at").toInteger();
    QString peerId = (msg.senderId == m_userId) ? msg.recipientId : msg.senderId;
    emit messageReceived(peerId, msg, obj.value("sender_username").toString());
  }
}

void SocialClient::refreshFriends() {
  if (m_accessToken.isEmpty() || !APPLICATION) {
    return;
  }
  QNetworkReply *reply =
      APPLICATION->network()->get(makeAuthedRequest("/api/social/friends"));
  connect(reply, &QNetworkReply::finished, this, [this, reply]() {
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError) {
      return;
    }
    QJsonObject root = QJsonDocument::fromJson(reply->readAll()).object();
    m_friends.clear();
    for (const auto &v : root.value("friends").toArray()) {
      QJsonObject o = v.toObject();
      SocialFriend f;
      f.userId = o.value("user_id").toString();
      f.username = o.value("username").toString();
      f.online = o.value("online").toBool(false);
      f.status = o.value("status").toString("offline");
      f.instanceName = o.value("instance_name").toString();
      f.mcVersion = o.value("mc_version").toString();
      f.coopRoomId = o.value("coop_room_id").toString();
      m_friends.append(f);
    }

    m_incoming.clear();
    for (const auto &v : root.value("incoming_requests").toArray()) {
      QJsonObject o = v.toObject();
      m_incoming.append({o.value("user_id").toString(),
                         o.value("username").toString(),
                         o.value("created_at").toInteger()});
    }

    m_outgoing.clear();
    for (const auto &v : root.value("outgoing_requests").toArray()) {
      QJsonObject o = v.toObject();
      m_outgoing.append({o.value("user_id").toString(),
                         o.value("username").toString(),
                         o.value("created_at").toInteger()});
    }
    emit friendsUpdated();
  });
}

void SocialClient::sendFriendRequest(const QString &username) {
  if (m_accessToken.isEmpty() || !APPLICATION) {
    return;
  }
  QJsonObject body;
  body["username"] = username.trimmed().toLower();
  QNetworkReply *reply = APPLICATION->network()->post(
      makeAuthedRequest("/api/social/friends/request"),
      QJsonDocument(body).toJson(QJsonDocument::Compact));
  connect(reply, &QNetworkReply::finished, this, [this, reply]() {
    reply->deleteLater();
    QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
    if (reply->error() != QNetworkReply::NoError) {
      emit actionStatus(obj.value("error").toString(reply->errorString()), true);
      return;
    }
    QString st = obj.value("status").toString();
    emit actionStatus(
        st == "accepted" ? tr("Friend added!") : tr("Friend request sent!"),
        false);
    refreshFriends();
  });
}

void SocialClient::respondFriendRequest(const QString &userId,
                                        const QString &action) {
  if (m_accessToken.isEmpty() || !APPLICATION) {
    return;
  }
  QJsonObject body;
  body["user_id"] = userId;
  body["action"] = action;
  QNetworkReply *reply = APPLICATION->network()->post(
      makeAuthedRequest("/api/social/friends/respond"),
      QJsonDocument(body).toJson(QJsonDocument::Compact));
  connect(reply, &QNetworkReply::finished, this, [this, reply]() {
    reply->deleteLater();
    refreshFriends();
  });
}

void SocialClient::removeFriend(const QString &userId) {
  if (m_accessToken.isEmpty() || !APPLICATION) {
    return;
  }
  QNetworkReply *reply = APPLICATION->network()->deleteResource(
      makeAuthedRequest("/api/social/friends/" + userId));
  connect(reply, &QNetworkReply::finished, this, [this, reply]() {
    reply->deleteLater();
    refreshFriends();
  });
}

void SocialClient::fetchMessages(const QString &peerId) {
  if (m_accessToken.isEmpty() || !APPLICATION) {
    return;
  }
  QNetworkReply *reply = APPLICATION->network()->get(
      makeAuthedRequest("/api/social/messages/" + peerId));
  connect(reply, &QNetworkReply::finished, this, [this, reply, peerId]() {
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError) {
      return;
    }
    QJsonObject root = QJsonDocument::fromJson(reply->readAll()).object();
    QVector<SocialMessage> msgs;
    for (const auto &v : root.value("messages").toArray()) {
      QJsonObject m = v.toObject();
      SocialMessage sm;
      sm.id = m.value("id").toInteger();
      sm.senderId = m.value("sender_id").toString();
      sm.recipientId = m.value("recipient_id").toString();
      sm.body = m.value("body").toString();
      sm.msgType = m.value("msg_type").toString("text");
      sm.roomId = m.value("room_id").toString();
      sm.createdAt = m.value("created_at").toInteger();
      msgs.append(sm);
    }
    emit messagesLoaded(peerId, msgs);
  });
}

void SocialClient::sendMessage(const QString &peerId, const QString &bodyText,
                               const QString &msgType, const QString &roomId) {
  if (m_accessToken.isEmpty() || !APPLICATION) {
    return;
  }
  QJsonObject body;
  body["body"] = bodyText;
  body["msg_type"] = msgType;
  if (!roomId.isEmpty()) {
    body["room_id"] = roomId;
  }
  QNetworkReply *reply = APPLICATION->network()->post(
      makeAuthedRequest("/api/social/messages/" + peerId),
      QJsonDocument(body).toJson(QJsonDocument::Compact));
  connect(reply, &QNetworkReply::finished, this, [this, reply, peerId]() {
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError) {
      return;
    }
    QJsonObject m = QJsonDocument::fromJson(reply->readAll())
                        .object()
                        .value("message")
                        .toObject();
    SocialMessage sm;
    sm.id = m.value("id").toInteger();
    sm.senderId = m.value("sender_id").toString();
    sm.recipientId = m.value("recipient_id").toString();
    sm.body = m.value("body").toString();
    sm.msgType = m.value("msg_type").toString("text");
    sm.roomId = m.value("room_id").toString();
    sm.createdAt = m.value("created_at").toInteger();
    emit messageReceived(peerId, sm, m_username);
  });
}

void SocialClient::updatePresence(const QString &status,
                                  const QString &instanceName,
                                  const QString &mcVersion,
                                  const QString &coopRoomId) {
  m_lastStatus = status;
  m_lastInstance = instanceName;
  m_lastMcVersion = mcVersion;
  m_lastCoopRoomId = coopRoomId;
  if (!m_wsConnected) {
    return;
  }
  QJsonObject payload;
  payload["type"] = "presence";
  payload["status"] = status;
  if (!instanceName.isEmpty())
    payload["instance_name"] = instanceName;
  if (!mcVersion.isEmpty())
    payload["mc_version"] = mcVersion;
  if (!coopRoomId.isEmpty())
    payload["coop_room_id"] = coopRoomId;
  m_ws.sendTextMessage(
      QString::fromUtf8(QJsonDocument(payload).toJson(QJsonDocument::Compact)));
}
