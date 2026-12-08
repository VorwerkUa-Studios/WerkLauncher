#pragma once

#include "social/SocialClient.h"
#include <QDialog>
#include <QVariantList>

class FriendsDialog : public QDialog {
  Q_OBJECT
  Q_PROPERTY(bool hasCredentials READ hasCredentials NOTIFY stateChanged)
  Q_PROPERTY(bool isConnected READ isConnected NOTIFY stateChanged)
  Q_PROPERTY(QString currentUsername READ currentUsername NOTIFY stateChanged)
  Q_PROPERTY(bool isHosting READ isHosting NOTIFY stateChanged)
  Q_PROPERTY(int hostPort READ hostPort NOTIFY stateChanged)
  Q_PROPERTY(QString hostRoomId READ hostRoomId NOTIFY stateChanged)
  Q_PROPERTY(int hostGuestCount READ hostGuestCount NOTIFY stateChanged)
  Q_PROPERTY(bool isClientActive READ isClientActive NOTIFY stateChanged)
  Q_PROPERTY(QString clientLocalAddress READ clientLocalAddress NOTIFY stateChanged)
  Q_PROPERTY(QVariantList friendsList READ friendsList NOTIFY stateChanged)
  Q_PROPERTY(QVariantList requestsList READ requestsList NOTIFY stateChanged)
  Q_PROPERTY(QVariantList messagesList READ messagesList NOTIFY messagesChanged)
  Q_PROPERTY(QString selectedPeerId READ selectedPeerId NOTIFY selectionChanged)
  Q_PROPERTY(QString selectedPeerName READ selectedPeerName NOTIFY selectionChanged)
  Q_PROPERTY(QString selectedPeerRoomId READ selectedPeerRoomId NOTIFY selectionChanged)
  Q_PROPERTY(QString statusNotice READ statusNotice NOTIFY noticeChanged)
  Q_PROPERTY(bool statusNoticeError READ statusNoticeError NOTIFY noticeChanged)

public:
  explicit FriendsDialog(QWidget *parent = nullptr);
  ~FriendsDialog() override = default;

  bool hasCredentials() const;
  bool isConnected() const;
  QString currentUsername() const;
  bool isHosting() const;
  int hostPort() const;
  QString hostRoomId() const;
  int hostGuestCount() const;
  bool isClientActive() const;
  QString clientLocalAddress() const;

  QVariantList friendsList() const { return m_friends; }
  QVariantList requestsList() const { return m_requests; }
  QVariantList messagesList() const { return m_messages; }

  QString selectedPeerId() const { return m_selectedPeerId; }
  QString selectedPeerName() const { return m_selectedPeerName; }
  QString selectedPeerRoomId() const { return m_selectedPeerRoomId; }
  QString statusNotice() const { return m_statusNotice; }
  bool statusNoticeError() const { return m_statusNoticeError; }

  Q_INVOKABLE void sendFriendRequest(const QString &username);
  Q_INVOKABLE void respondFriendRequest(const QString &userId, const QString &action);
  Q_INVOKABLE void removeFriend(const QString &userId);
  Q_INVOKABLE void selectPeer(const QString &userId, const QString &username, const QString &roomId);
  Q_INVOKABLE void sendMessage(const QString &text);
  Q_INVOKABLE void toggleHost(int lanPort, const QString &worldName, int maxPlayers);
  Q_INVOKABLE void inviteSelectedPeer(const QString &worldName);
  Q_INVOKABLE void joinRoom(const QString &roomId, const QString &hostName);
  Q_INVOKABLE void stopClientTunnel();
  Q_INVOKABLE void copyText(const QString &text);

signals:
  void stateChanged();
  void messagesChanged();
  void selectionChanged();
  void noticeChanged();

private slots:
  void rebuildModels();
  void onMessagesLoaded(const QString &peerId, const QVector<SocialMessage> &messages);
  void onMessageReceived(const QString &peerId, const SocialMessage &message, const QString &senderUsername);

private:
  void setNotice(const QString &msg, bool isError = false);
  QVariantMap messageToMap(const SocialMessage &m) const;

  QVariantList m_friends;
  QVariantList m_requests;
  QVariantList m_messages;
  QString m_selectedPeerId;
  QString m_selectedPeerName;
  QString m_selectedPeerRoomId;
  QString m_statusNotice;
  bool m_statusNoticeError = false;
};
