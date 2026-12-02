#pragma once

#include "social/SocialClient.h"
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QTextBrowser>

class FriendsDialog : public QDialog {
  Q_OBJECT
public:
  explicit FriendsDialog(QWidget *parent = nullptr);
  ~FriendsDialog() override = default;

private slots:
  void refreshUI();
  void onAddFriend();
  void onFriendSelected();
  void onSendMessage();
  void onHostToggle();
  void onInviteToRoom();
  void onJoinRoom(const QString &roomId, const QString &hostName);
  void onMessagesLoaded(const QString &peerId,
                        const QVector<SocialMessage> &messages);
  void onMessageReceived(const QString &peerId, const SocialMessage &message,
                         const QString &senderUsername);

private:
  void appendMessageToView(const SocialMessage &msg);
  QString selectedPeerId() const;

  QLabel *m_statusLabel = nullptr;
  QSpinBox *m_lanPortSpin = nullptr;
  QSpinBox *m_maxPlayersSpin = nullptr;
  QLineEdit *m_worldNameEdit = nullptr;
  QPushButton *m_hostToggleBtn = nullptr;
  QLabel *m_hostInfoLabel = nullptr;
  QLabel *m_clientTunnelLabel = nullptr;

  QLineEdit *m_addFriendEdit = nullptr;
  QPushButton *m_addFriendBtn = nullptr;
  QListWidget *m_requestsList = nullptr;
  QListWidget *m_friendsList = nullptr;

  QLabel *m_chatHeader = nullptr;
  QPushButton *m_joinBtn = nullptr;
  QPushButton *m_inviteBtn = nullptr;
  QTextBrowser *m_chatView = nullptr;
  QLineEdit *m_chatInput = nullptr;
  QPushButton *m_sendBtn = nullptr;

  QString m_selectedPeerId;
  QString m_selectedPeerName;
  QString m_selectedPeerRoomId;
};
