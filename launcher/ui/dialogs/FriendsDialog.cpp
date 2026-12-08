#include "FriendsDialog.h"

#include "Application.h"
#include "social/CoopTunnel.h"
#include "ui/GuiUtil.h"
#include "ui/widgets/CustomTitleBar.h"
#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QQuickWidget>
#include <QUrl>
#include <QVBoxLayout>

FriendsDialog::FriendsDialog(QWidget *parent) : QDialog(parent) {
  setWindowFlags(Qt::FramelessWindowHint | windowFlags());
  setWindowTitle(tr("Friends & Co-op Tunnel"));
  resize(880, 600);

  auto *mainLayout = new QVBoxLayout(this);
  mainLayout->setContentsMargins(0, 0, 0, 0);
  mainLayout->setSpacing(0);

  auto *titleBar = new CustomTitleBar(this);
  titleBar->setTitle(tr("Friends & Co-op Tunnel"));
  mainLayout->addWidget(titleBar);

  auto *qmlWidget = GuiUtil::createQuickWidget(this);
  qmlWidget->setObjectName(QStringLiteral("friendsDialogQml"));
  qmlWidget->setResizeMode(QQuickWidget::SizeRootObjectToView);
  qmlWidget->setInitialProperties(
      {{QStringLiteral("dialogController"),
        QVariant::fromValue(static_cast<QObject *>(this))}});

  connect(qmlWidget, &QQuickWidget::statusChanged, this,
          [qmlWidget](QQuickWidget::Status status) {
            if (status == QQuickWidget::Error) {
              for (const auto &err : qmlWidget->errors()) {
                qCritical() << "FriendsDialog QML error:" << err.toString();
              }
            }
          });

  qmlWidget->setSource(QUrl(QStringLiteral("qrc:/qml/FriendsDialog.qml")));
  mainLayout->addWidget(qmlWidget, 1);

  auto *social = APPLICATION->socialClient();
  auto *host = APPLICATION->coopHost();
  auto *client = APPLICATION->coopClient();

  if (social) {
    connect(social, &SocialClient::connectionChanged, this,
            &FriendsDialog::rebuildModels);
    connect(social, &SocialClient::friendsUpdated, this,
            &FriendsDialog::rebuildModels);
    connect(social, &SocialClient::messagesLoaded, this,
            &FriendsDialog::onMessagesLoaded);
    connect(social, &SocialClient::messageReceived, this,
            &FriendsDialog::onMessageReceived);
    connect(social, &SocialClient::actionStatus, this,
            [this](const QString &msg, bool isError) {
              setNotice(msg, isError);
            });
    social->refreshFriends();
  }

  if (host) {
    connect(host, &CoopTunnelHost::started, this, [this](const QString &) {
      rebuildModels();
    });
    connect(host, &CoopTunnelHost::stopped, this,
            &FriendsDialog::rebuildModels);
    connect(host, &CoopTunnelHost::guestCountChanged, this,
            [this](int) { rebuildModels(); });
    connect(host, &CoopTunnelHost::errorOccurred, this,
            [this](const QString &err) {
              setNotice(err, true);
              rebuildModels();
            });
  }

  if (client) {
    connect(client, &CoopTunnelClient::ready, this,
            [this](const QString &addr) {
              copyText(addr);
              setNotice(tr("Tunnel ready: %1 (copied to clipboard)").arg(addr));
              rebuildModels();
            });
    connect(client, &CoopTunnelClient::stopped, this,
            &FriendsDialog::rebuildModels);
    connect(client, &CoopTunnelClient::errorOccurred, this,
            [this](const QString &err) { setNotice(err, true); });
  }

  rebuildModels();
  GuiUtil::fitWindowToAvailableScreen(this, size());
}

bool FriendsDialog::hasCredentials() const {
  auto *s = APPLICATION->socialClient();
  return s && s->hasCredentials();
}

bool FriendsDialog::isConnected() const {
  auto *s = APPLICATION->socialClient();
  return s && s->isConnected();
}

QString FriendsDialog::currentUsername() const {
  auto *s = APPLICATION->socialClient();
  return s ? s->currentUsername() : QString();
}

bool FriendsDialog::isHosting() const {
  auto *h = APPLICATION->coopHost();
  return h && h->isActive();
}

int FriendsDialog::hostPort() const {
  auto *h = APPLICATION->coopHost();
  return h ? h->lanPort() : 25565;
}

QString FriendsDialog::hostRoomId() const {
  auto *h = APPLICATION->coopHost();
  return h ? h->roomId() : QString();
}

int FriendsDialog::hostGuestCount() const {
  auto *h = APPLICATION->coopHost();
  return h ? h->connectedGuests() : 0;
}

bool FriendsDialog::isClientActive() const {
  auto *c = APPLICATION->coopClient();
  return c && c->isActive();
}

QString FriendsDialog::clientLocalAddress() const {
  auto *c = APPLICATION->coopClient();
  return (c && c->isActive()) ? c->localAddress() : QString();
}

void FriendsDialog::setNotice(const QString &msg, bool isError) {
  m_statusNotice = msg;
  m_statusNoticeError = isError;
  emit noticeChanged();
}

void FriendsDialog::rebuildModels() {
  m_friends.clear();
  m_requests.clear();

  if (auto *social = APPLICATION->socialClient()) {
    for (const auto &r : social->incomingRequests()) {
      QVariantMap item;
      item["userId"] = r.userId;
      item["username"] = r.username;
      m_requests.append(item);
    }

    m_selectedPeerRoomId.clear();
    for (const auto &f : social->friends()) {
      QVariantMap item;
      item["userId"] = f.userId;
      item["username"] = f.username;
      item["online"] = f.online;
      item["status"] = f.status;
      item["instanceName"] = f.instanceName;
      item["coopRoomId"] = f.coopRoomId;
      m_friends.append(item);

      if (f.userId == m_selectedPeerId) {
        m_selectedPeerRoomId = f.coopRoomId;
      }
    }
  }

  emit stateChanged();
  emit selectionChanged();
}

void FriendsDialog::sendFriendRequest(const QString &username) {
  if (auto *s = APPLICATION->socialClient()) {
    s->sendFriendRequest(username.trimmed());
  }
}

void FriendsDialog::respondFriendRequest(const QString &userId,
                                         const QString &action) {
  if (auto *s = APPLICATION->socialClient()) {
    s->respondFriendRequest(userId, action);
  }
}

void FriendsDialog::removeFriend(const QString &userId) {
  if (auto *s = APPLICATION->socialClient()) {
    s->removeFriend(userId);
    if (m_selectedPeerId == userId) {
      m_selectedPeerId.clear();
      m_selectedPeerName.clear();
      m_selectedPeerRoomId.clear();
      m_messages.clear();
      emit selectionChanged();
      emit messagesChanged();
    }
  }
}

void FriendsDialog::selectPeer(const QString &userId, const QString &username,
                               const QString &roomId) {
  m_selectedPeerId = userId;
  m_selectedPeerName = username;
  m_selectedPeerRoomId = roomId;
  m_messages.clear();
  emit selectionChanged();
  emit messagesChanged();

  if (auto *s = APPLICATION->socialClient()) {
    s->fetchMessages(userId);
  }
}

void FriendsDialog::sendMessage(const QString &text) {
  QString trimmed = text.trimmed();
  if (trimmed.isEmpty() || m_selectedPeerId.isEmpty())
    return;
  if (auto *s = APPLICATION->socialClient()) {
    s->sendMessage(m_selectedPeerId, trimmed);
  }
}

void FriendsDialog::toggleHost(int lanPort, const QString &worldName,
                               int maxPlayers) {
  auto *host = APPLICATION->coopHost();
  if (!host)
    return;
  if (host->isActive()) {
    host->stop();
  } else {
    host->start(static_cast<quint16>(lanPort), worldName.trimmed(), "1.21",
                maxPlayers);
  }
}

void FriendsDialog::inviteSelectedPeer(const QString &worldName) {
  auto *s = APPLICATION->socialClient();
  auto *h = APPLICATION->coopHost();
  if (!s || !h || !h->isActive() || m_selectedPeerId.isEmpty())
    return;
  s->sendMessage(m_selectedPeerId,
                 tr("Join my Minecraft world (%1)!").arg(worldName.trimmed()),
                 "coop_invite", h->roomId());
}

void FriendsDialog::joinRoom(const QString &roomId, const QString &hostName) {
  auto *c = APPLICATION->coopClient();
  if (!c || roomId.isEmpty())
    return;
  if (c->start(roomId)) {
    copyText(c->localAddress());
    setNotice(tr("Connected to %1! Paste in Direct Connect: %2")
                  .arg(hostName, c->localAddress()));
    rebuildModels();
  }
}

void FriendsDialog::stopClientTunnel() {
  if (auto *c = APPLICATION->coopClient()) {
    c->stop();
  }
}

void FriendsDialog::copyText(const QString &text) {
  QApplication::clipboard()->setText(text);
}

QVariantMap FriendsDialog::messageToMap(const SocialMessage &m) const {
  auto *s = APPLICATION->socialClient();
  QVariantMap map;
  map["isMe"] = s && (m.senderId == s->currentUserId());
  map["body"] = m.body;
  map["msgType"] = m.msgType;
  map["roomId"] = m.roomId;
  map["time"] = QDateTime::fromSecsSinceEpoch(m.createdAt).toString("HH:mm");
  return map;
}

void FriendsDialog::onMessagesLoaded(const QString &peerId,
                                     const QVector<SocialMessage> &messages) {
  if (peerId != m_selectedPeerId)
    return;
  m_messages.clear();
  for (const auto &m : messages) {
    m_messages.append(messageToMap(m));
  }
  emit messagesChanged();
}

void FriendsDialog::onMessageReceived(const QString &peerId,
                                      const SocialMessage &message,
                                      const QString &) {
  if (peerId != m_selectedPeerId)
    return;
  m_messages.append(messageToMap(message));
  emit messagesChanged();
}
