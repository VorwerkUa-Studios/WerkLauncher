#include "FriendsDialog.h"

#include "Application.h"
#include "social/CoopTunnel.h"
#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QSplitter>
#include <QVBoxLayout>

FriendsDialog::FriendsDialog(QWidget *parent) : QDialog(parent) {
  setWindowTitle(tr("Friends & Co-op Tunnel"));
  resize(820, 560);

  auto *root = new QVBoxLayout(this);

  // Top Co-op Host & Status bar
  auto *coopBox = new QGroupBox(tr("Co-op Tunnel (No Radmin / Tailscale needed)"), this);
  auto *coopLayout = new QVBoxLayout(coopBox);

  auto *topRow = new QHBoxLayout();
  m_statusLabel = new QLabel(this);
  topRow->addWidget(m_statusLabel, 1);
  coopLayout->addLayout(topRow);

  auto *hostRow = new QHBoxLayout();
  hostRow->addWidget(new QLabel(tr("Minecraft LAN Port:"), this));
  m_lanPortSpin = new QSpinBox(this);
  m_lanPortSpin->setRange(1024, 65535);
  m_lanPortSpin->setValue(25565);
  hostRow->addWidget(m_lanPortSpin);

  hostRow->addWidget(new QLabel(tr("Max:"), this));
  m_maxPlayersSpin = new QSpinBox(this);
  m_maxPlayersSpin->setRange(1, 50);
  m_maxPlayersSpin->setValue(10);
  hostRow->addWidget(m_maxPlayersSpin);

  m_worldNameEdit = new QLineEdit(this);
  m_worldNameEdit->setPlaceholderText(tr("World / Modpack name (optional)"));
  m_worldNameEdit->setText(tr("My Minecraft World"));
  hostRow->addWidget(m_worldNameEdit, 1);

  m_hostToggleBtn = new QPushButton(tr("Open World to Friends"), this);
  hostRow->addWidget(m_hostToggleBtn);
  coopLayout->addLayout(hostRow);

  m_hostInfoLabel = new QLabel(this);
  m_hostInfoLabel->setVisible(false);
  coopLayout->addWidget(m_hostInfoLabel);

  m_clientTunnelLabel = new QLabel(this);
  m_clientTunnelLabel->setVisible(false);
  m_clientTunnelLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
  coopLayout->addWidget(m_clientTunnelLabel);

  root->addWidget(coopBox);

  // Main splitter: Friends (left) | Chat (right)
  auto *splitter = new QSplitter(Qt::Horizontal, this);

  auto *leftWidget = new QWidget(this);
  auto *leftLayout = new QVBoxLayout(leftWidget);
  leftLayout->setContentsMargins(0, 0, 0, 0);

  auto *addRow = new QHBoxLayout();
  m_addFriendEdit = new QLineEdit(this);
  m_addFriendEdit->setPlaceholderText(tr("Friend's nickname..."));
  m_addFriendBtn = new QPushButton(tr("Add"), this);
  addRow->addWidget(m_addFriendEdit, 1);
  addRow->addWidget(m_addFriendBtn);
  leftLayout->addLayout(addRow);

  leftLayout->addWidget(new QLabel(tr("Friend Requests:"), this));
  m_requestsList = new QListWidget(this);
  m_requestsList->setMaximumHeight(110);
  leftLayout->addWidget(m_requestsList);

  leftLayout->addWidget(new QLabel(tr("Friends:"), this));
  m_friendsList = new QListWidget(this);
  leftLayout->addWidget(m_friendsList, 1);

  splitter->addWidget(leftWidget);

  auto *rightWidget = new QWidget(this);
  auto *rightLayout = new QVBoxLayout(rightWidget);
  rightLayout->setContentsMargins(0, 0, 0, 0);

  auto *chatTop = new QHBoxLayout();
  m_chatHeader = new QLabel(tr("Select a friend to chat or join"), this);
  m_joinBtn = new QPushButton(tr("Join World"), this);
  m_joinBtn->setVisible(false);
  m_inviteBtn = new QPushButton(tr("Invite to World"), this);
  m_inviteBtn->setVisible(false);
  chatTop->addWidget(m_chatHeader, 1);
  chatTop->addWidget(m_joinBtn);
  chatTop->addWidget(m_inviteBtn);
  rightLayout->addLayout(chatTop);

  m_chatView = new QTextBrowser(this);
  rightLayout->addWidget(m_chatView, 1);

  auto *sendRow = new QHBoxLayout();
  m_chatInput = new QLineEdit(this);
  m_chatInput->setPlaceholderText(tr("Write a message..."));
  m_sendBtn = new QPushButton(tr("Send"), this);
  sendRow->addWidget(m_chatInput, 1);
  sendRow->addWidget(m_sendBtn);
  rightLayout->addLayout(sendRow);

  splitter->addWidget(rightWidget);
  splitter->setStretchFactor(0, 2);
  splitter->setStretchFactor(1, 3);
  root->addWidget(splitter, 1);

  auto *social = APPLICATION->socialClient();
  auto *host = APPLICATION->coopHost();
  auto *client = APPLICATION->coopClient();

  connect(m_addFriendBtn, &QPushButton::clicked, this,
          &FriendsDialog::onAddFriend);
  connect(m_addFriendEdit, &QLineEdit::returnPressed, this,
          &FriendsDialog::onAddFriend);
  connect(m_friendsList, &QListWidget::itemSelectionChanged, this,
          &FriendsDialog::onFriendSelected);
  connect(m_sendBtn, &QPushButton::clicked, this,
          &FriendsDialog::onSendMessage);
  connect(m_chatInput, &QLineEdit::returnPressed, this,
          &FriendsDialog::onSendMessage);
  connect(m_hostToggleBtn, &QPushButton::clicked, this,
          &FriendsDialog::onHostToggle);
  connect(m_inviteBtn, &QPushButton::clicked, this,
          &FriendsDialog::onInviteToRoom);
  connect(m_joinBtn, &QPushButton::clicked, this, [this]() {
    if (!m_selectedPeerRoomId.isEmpty()) {
      onJoinRoom(m_selectedPeerRoomId, m_selectedPeerName);
    }
  });

  if (social) {
    connect(social, &SocialClient::connectionChanged, this,
            &FriendsDialog::refreshUI);
    connect(social, &SocialClient::friendsUpdated, this,
            &FriendsDialog::refreshUI);
    connect(social, &SocialClient::messagesLoaded, this,
            &FriendsDialog::onMessagesLoaded);
    connect(social, &SocialClient::messageReceived, this,
            &FriendsDialog::onMessageReceived);
    connect(social, &SocialClient::actionStatus, this,
            [this](const QString &msg, bool isError) {
              if (isError) {
                QMessageBox::warning(this, tr("Friends"), msg);
              } else {
                QMessageBox::information(this, tr("Friends"), msg);
              }
            });
    social->refreshFriends();
  }

  if (host) {
    connect(host, &CoopTunnelHost::started, this, [this](const QString &) {
      refreshUI();
    });
    connect(host, &CoopTunnelHost::stopped, this, [this]() { refreshUI(); });
    connect(host, &CoopTunnelHost::guestCountChanged, this,
            [this](int) { refreshUI(); });
    connect(host, &CoopTunnelHost::errorOccurred, this,
            [this](const QString &err) {
              QMessageBox::critical(this, tr("Co-op Host Error"), err);
              refreshUI();
            });
  }

  if (client) {
    connect(client, &CoopTunnelClient::ready, this,
            [this](const QString &addr) {
              QApplication::clipboard()->setText(addr);
              m_clientTunnelLabel->setText(
                  tr("Connected to friend's tunnel! Paste in Minecraft Direct Connect: <b>%1</b> (copied to clipboard)")
                      .arg(addr));
              m_clientTunnelLabel->setVisible(true);
            });
    connect(client, &CoopTunnelClient::stopped, this, [this]() {
      m_clientTunnelLabel->setVisible(false);
    });
  }

  refreshUI();
}

void FriendsDialog::refreshUI() {
  auto *social = APPLICATION->socialClient();
  auto *host = APPLICATION->coopHost();
  auto *client = APPLICATION->coopClient();

  if (!social || !social->hasCredentials()) {
    m_statusLabel->setText(
        tr("<b>Status:</b> Log in with an Oracle account to use Friends & Co-op."));
    m_addFriendBtn->setEnabled(false);
    m_hostToggleBtn->setEnabled(false);
    m_sendBtn->setEnabled(false);
    return;
  }

  m_addFriendBtn->setEnabled(true);
  m_hostToggleBtn->setEnabled(true);
  m_sendBtn->setEnabled(!m_selectedPeerId.isEmpty());

  m_statusLabel->setText(
      social->isConnected()
          ? tr("<b>Status:</b> Online as <b>%1</b>")
                .arg(social->currentUsername().toHtmlEscaped())
          : tr("<b>Status:</b> Reconnecting to Oracle social server..."));

  if (host && host->isActive()) {
    m_hostToggleBtn->setText(tr("Stop Hosting"));
    m_lanPortSpin->setEnabled(false);
    m_maxPlayersSpin->setEnabled(false);
    m_worldNameEdit->setEnabled(false);
    m_hostInfoLabel->setText(
        tr("Hosting LAN port <b>%1</b> | Room: <code>%2</code> | Connected guests: <b>%3</b>")
            .arg(host->lanPort())
            .arg(host->roomId())
            .arg(host->connectedGuests()));
    m_hostInfoLabel->setVisible(true);
  } else {
    m_hostToggleBtn->setText(tr("Open World to Friends"));
    m_lanPortSpin->setEnabled(true);
    m_maxPlayersSpin->setEnabled(true);
    m_worldNameEdit->setEnabled(true);
    m_hostInfoLabel->setVisible(false);
  }

  if (client && client->isActive()) {
    m_clientTunnelLabel->setText(
        tr("Connected to friend's tunnel! Minecraft Direct Connect: <b>%1</b>")
            .arg(client->localAddress()));
    m_clientTunnelLabel->setVisible(true);
  }

  // Incoming requests
  m_requestsList->clear();
  for (const auto &req : social->incomingRequests()) {
    auto *item = new QListWidgetItem(m_requestsList);
    auto *rowWidget = new QWidget(m_requestsList);
    auto *rowLayout = new QHBoxLayout(rowWidget);
    rowLayout->setContentsMargins(4, 2, 4, 2);
    rowLayout->addWidget(new QLabel(req.username, rowWidget), 1);
    auto *acceptBtn = new QPushButton(tr("Accept"), rowWidget);
    auto *declineBtn = new QPushButton(tr("Decline"), rowWidget);
    rowLayout->addWidget(acceptBtn);
    rowLayout->addWidget(declineBtn);

    QString uid = req.userId;
    connect(acceptBtn, &QPushButton::clicked, this, [social, uid]() {
      social->respondFriendRequest(uid, "accept");
    });
    connect(declineBtn, &QPushButton::clicked, this, [social, uid]() {
      social->respondFriendRequest(uid, "decline");
    });

    item->setSizeHint(rowWidget->sizeHint());
    m_requestsList->setItemWidget(item, rowWidget);
  }

  // Friends list
  m_friendsList->clear();
  m_selectedPeerRoomId.clear();
  for (const auto &f : social->friends()) {
    QString badge = tr("Offline");
    if (f.online) {
      if (!f.coopRoomId.isEmpty()) {
        badge = tr("Hosting: %1 [JOINABLE]").arg(f.instanceName);
      } else if (f.status == "playing" && !f.instanceName.isEmpty()) {
        badge = tr("Playing %1").arg(f.instanceName);
      } else {
        badge = tr("Online");
      }
    }
    auto *item =
        new QListWidgetItem(QString("%1  (%2)").arg(f.username, badge), m_friendsList);
    item->setData(Qt::UserRole, f.userId);
    item->setData(Qt::UserRole + 1, f.username);
    item->setData(Qt::UserRole + 2, f.coopRoomId);
    if (f.userId == m_selectedPeerId) {
      item->setSelected(true);
      m_selectedPeerRoomId = f.coopRoomId;
    }
  }

  m_joinBtn->setVisible(!m_selectedPeerRoomId.isEmpty());
  m_inviteBtn->setVisible(!m_selectedPeerId.isEmpty() && host && host->isActive());
}

void FriendsDialog::onAddFriend() {
  auto *social = APPLICATION->socialClient();
  if (!social)
    return;
  QString name = m_addFriendEdit->text().trimmed();
  if (name.isEmpty())
    return;
  social->sendFriendRequest(name);
  m_addFriendEdit->clear();
}

void FriendsDialog::onFriendSelected() {
  auto items = m_friendsList->selectedItems();
  if (items.isEmpty()) {
    return;
  }
  auto *item = items.first();
  m_selectedPeerId = item->data(Qt::UserRole).toString();
  m_selectedPeerName = item->data(Qt::UserRole + 1).toString();
  m_selectedPeerRoomId = item->data(Qt::UserRole + 2).toString();

  m_chatHeader->setText(
      tr("Chat with <b>%1</b>").arg(m_selectedPeerName.toHtmlEscaped()));
  m_sendBtn->setEnabled(true);
  m_joinBtn->setVisible(!m_selectedPeerRoomId.isEmpty());
  auto *host = APPLICATION->coopHost();
  m_inviteBtn->setVisible(host && host->isActive());

  m_chatView->clear();
  if (auto *social = APPLICATION->socialClient()) {
    social->fetchMessages(m_selectedPeerId);
  }
}

void FriendsDialog::onSendMessage() {
  auto *social = APPLICATION->socialClient();
  if (!social || m_selectedPeerId.isEmpty())
    return;
  QString text = m_chatInput->text().trimmed();
  if (text.isEmpty())
    return;
  social->sendMessage(m_selectedPeerId, text);
  m_chatInput->clear();
}

void FriendsDialog::onHostToggle() {
  auto *host = APPLICATION->coopHost();
  if (!host)
    return;
  if (host->isActive()) {
    host->stop();
  } else {
    host->start(static_cast<quint16>(m_lanPortSpin->value()),
                m_worldNameEdit->text().trimmed(), "1.21",
                m_maxPlayersSpin->value());
  }
}

void FriendsDialog::onInviteToRoom() {
  auto *social = APPLICATION->socialClient();
  auto *host = APPLICATION->coopHost();
  if (!social || !host || !host->isActive() || m_selectedPeerId.isEmpty())
    return;
  social->sendMessage(
      m_selectedPeerId,
      tr("Join my Minecraft world (%1)!").arg(m_worldNameEdit->text().trimmed()),
      "coop_invite", host->roomId());
}

void FriendsDialog::onJoinRoom(const QString &roomId, const QString &hostName) {
  auto *client = APPLICATION->coopClient();
  if (!client)
    return;
  if (client->start(roomId)) {
    QMessageBox::information(
        this, tr("Co-op Tunnel Ready"),
        tr("Tunnel to %1 is open!\n\nLocal address: %2\n(Already copied to clipboard — paste it in Minecraft -> Multiplayer -> Direct Connection)")
            .arg(hostName, client->localAddress()));
  }
}

void FriendsDialog::appendMessageToView(const SocialMessage &msg) {
  auto *social = APPLICATION->socialClient();
  bool isMe = social && (msg.senderId == social->currentUserId());
  QString sender = isMe ? tr("You") : m_selectedPeerName;
  QString timeStr =
      QDateTime::fromSecsSinceEpoch(msg.createdAt).toString("HH:mm");
  QString bodyHtml = msg.body.toHtmlEscaped();
  if (msg.msgType == "coop_invite" && !msg.roomId.isEmpty()) {
    bodyHtml += QString(" <i>[Co-op Room: %1]</i>")
                    .arg(msg.roomId.toHtmlEscaped());
  }
  m_chatView->append(QString("<span style='color:#888'>[%1]</span> <b>%2:</b> %3")
                         .arg(timeStr, sender.toHtmlEscaped(), bodyHtml));
}

void FriendsDialog::onMessagesLoaded(const QString &peerId,
                                     const QVector<SocialMessage> &messages) {
  if (peerId != m_selectedPeerId)
    return;
  m_chatView->clear();
  for (const auto &m : messages) {
    appendMessageToView(m);
  }
}

void FriendsDialog::onMessageReceived(const QString &peerId,
                                      const SocialMessage &message,
                                      const QString &) {
  if (peerId == m_selectedPeerId) {
    appendMessageToView(message);
  }
}
