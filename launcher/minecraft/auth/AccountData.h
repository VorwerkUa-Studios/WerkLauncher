#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QUrl>
#include <katabasis/Bits.h>

struct Skin {
  QString id;
  QString url;
  QString variant;

  QByteArray data;
};

struct Cape {
  QString id;
  QString url;
  QString alias;

  QByteArray data;
};

struct MinecraftEntitlement {
  bool ownsMinecraft = false;
  bool canPlayMinecraft = false;
  Katabasis::Validity validity = Katabasis::Validity::None;
};

struct MinecraftProfile {
  QString id;
  QString name;
  Skin skin;
  QString currentCape;
  QMap<QString, Cape> capes;
  Katabasis::Validity validity = Katabasis::Validity::None;
};
enum class AccountType { MSA, Mojang, Local, LittleSkin };

enum class AccountState {
  Unchecked,
  Offline,
  Working,
  Online,
  Errored,
  Expired,
  Gone,
  MustMigrate
};

struct AccountData {
  QJsonObject saveState() const;
  bool resumeStateFromV3(QJsonObject data);

  //! gamertag for MSA
  QString gamerTag() const;

  //! Yggdrasil access token, as passed to the game.
  QString accessToken() const;

  QString profileId() const;
  QString profileName() const;

  QString xid() const;

  QString lastError() const;

  Katabasis::Token msaToken;
  Katabasis::Token userToken;
  Katabasis::Token xboxApiToken;
  Katabasis::Token mojangservicesToken;

  Katabasis::Token yggdrasilToken;
  MinecraftProfile minecraftProfile;
  MinecraftEntitlement minecraftEntitlement;
  Katabasis::Validity validity_ = Katabasis::Validity::None;

  // runtime only information (not saved with the account)
  QString internalId;
  QString errorString;
  AccountType type = AccountType::MSA;
  AccountState accountState = AccountState::Unchecked;

  // Skin sync (optional for Local accounts)
  QString syncUsername;
  QString syncPassword;
  QString syncUrl;

  static QString defaultSyncUrl();
  static bool isSecureSyncUrl(const QUrl &url);
};
