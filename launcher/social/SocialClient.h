#pragma once

#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QVector>
#include <QWebSocket>

struct SocialFriend {
  QString userId;
  QString username;
  bool online = false;
  QString status = "offline"; // "offline" | "online" | "playing"
  QString instanceName;
  QString mcVersion;
  QString coopRoomId;
};

struct SocialRequest {
  QString userId;
  QString username;
  qint64 createdAt = 0;
};

struct SocialMessage {
  qint64 id = 0;
  QString senderId;
  QString recipientId;
  QString body;
  QString msgType = "text"; // "text" | "coop_invite"
  QString roomId;
  qint64 createdAt = 0;
};

class SocialClient : public QObject {
  Q_OBJECT
public:
  explicit SocialClient(QObject *parent = nullptr);
  ~SocialClient() override;

  static QString baseApiUrl();

  void setCredentials(const QString &accessToken, const QString &userId,
                      const QString &username);
  void clearCredentials();

  bool isConnected() const { return m_wsConnected; }
  bool hasCredentials() const { return !m_accessToken.isEmpty(); }
  QString currentUserId() const { return m_userId; }
  QString currentUsername() const { return m_username; }
  QString accessToken() const { return m_accessToken; }

  const QVector<SocialFriend> &friends() const { return m_friends; }
  const QVector<SocialRequest> &incomingRequests() const { return m_incoming; }
  const QVector<SocialRequest> &outgoingRequests() const { return m_outgoing; }

  void connectWebSocket();
  void disconnectWebSocket();

  void refreshFriends();
  void sendFriendRequest(const QString &username);
  void respondFriendRequest(const QString &userId, const QString &action);
  void removeFriend(const QString &userId);

  void fetchMessages(const QString &peerId);
  void sendMessage(const QString &peerId, const QString &body,
                   const QString &msgType = "text",
                   const QString &roomId = QString());

  void updatePresence(const QString &status,
                      const QString &instanceName = QString(),
                      const QString &mcVersion = QString(),
                      const QString &coopRoomId = QString());

signals:
  void connectionChanged(bool connected);
  void friendsUpdated();
  void friendRequestReceived(const QString &userId, const QString &username);
  void messagesLoaded(const QString &peerId,
                      const QVector<SocialMessage> &messages);
  void messageReceived(const QString &peerId, const SocialMessage &message,
                       const QString &senderUsername);
  void actionStatus(const QString &message, bool isError);

private slots:
  void onWsConnected();
  void onWsDisconnected();
  void onWsTextMessage(const QString &message);

private:
  QNetworkRequest makeAuthedRequest(const QString &path) const;

  QString m_accessToken;
  QString m_userId;
  QString m_username;

  QWebSocket m_ws;
  QTimer m_reconnectTimer;
  bool m_wsConnected = false;

  QString m_lastStatus = "online";
  QString m_lastInstance;
  QString m_lastMcVersion;
  QString m_lastCoopRoomId;

  QVector<SocialFriend> m_friends;
  QVector<SocialRequest> m_incoming;
  QVector<SocialRequest> m_outgoing;
};
