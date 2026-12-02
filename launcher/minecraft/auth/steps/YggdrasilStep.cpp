/* Copyright 2025 MultiMC Contributors
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "YggdrasilStep.h"
#include "Application.h"
#include "minecraft/auth/AccountVault.h"
#include "minecraft/auth/AuthRequest.h"
#include "minecraft/auth/Parsers.h"
#include <QDateTime>
#include <QHttpMultiPart>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QTimeZone>
#include <QUuid>

namespace {

QString resolveSyncUrl(const AccountData *data) {
  QString syncUrl = data->syncUrl;
  if (syncUrl.isEmpty() && APPLICATION) {
    syncUrl = APPLICATION->settings()->get("GlobalSkinSyncUrl").toString();
  }
  if (syncUrl.isEmpty()) {
    syncUrl = AccountData::defaultSyncUrl();
  }
  while (syncUrl.endsWith('/')) {
    syncUrl.chop(1);
  }
  return syncUrl;
}

QUrl buildEndpointUrl(const QString &base, const QString &suffix) {
  QUrl url(base);
  if (url.scheme().isEmpty()) {
    url.setScheme("https");
  }
  QString path = url.path();
  while (path.endsWith('/')) {
    path.chop(1);
  }
  url.setPath(path + suffix);
  return url;
}

bool isTransientNetworkError(QNetworkReply::NetworkError err) {
  switch (err) {
  case QNetworkReply::ConnectionRefusedError:
  case QNetworkReply::RemoteHostClosedError:
  case QNetworkReply::HostNotFoundError:
  case QNetworkReply::TimeoutError:
  case QNetworkReply::TemporaryNetworkFailureError:
  case QNetworkReply::NetworkSessionFailedError:
  case QNetworkReply::ProxyConnectionRefusedError:
  case QNetworkReply::ProxyNotFoundError:
  case QNetworkReply::ProxyTimeoutError:
  case QNetworkReply::UnknownNetworkError:
    return true;
  default:
    return false;
  }
}

QString ensureClientToken(AccountData *data) {
  QString ct = data->yggdrasilToken.extra.value("clientToken").toString();
  if (ct.isEmpty()) {
    ct = QUuid::createUuid().toString(QUuid::WithoutBraces);
    data->yggdrasilToken.extra["clientToken"] = ct;
  }
  return ct;
}

void applyYggdrasilAuthResponse(AccountData *data, const QJsonObject &root) {
  QString token = root.value("accessToken").toString();
  data->yggdrasilToken.token = token;
  data->yggdrasilToken.persistent = true;
  data->yggdrasilToken.validity = Katabasis::Validity::Certain;
  data->yggdrasilToken.issueInstant = QDateTime::currentDateTimeUtc();

  qint64 expiresAt = root.value("expiresAt").toInteger(0);
  if (expiresAt > 0) {
    data->yggdrasilToken.notAfter =
        QDateTime::fromSecsSinceEpoch(expiresAt, QTimeZone::utc());
  } else {
    data->yggdrasilToken.notAfter =
        data->yggdrasilToken.issueInstant.addDays(30);
  }

  QString ct = root.value("clientToken").toString();
  if (!ct.isEmpty()) {
    data->yggdrasilToken.extra["clientToken"] = ct;
  }

  QJsonObject selectedProfile = root.value("selectedProfile").toObject();
  if (!selectedProfile.isEmpty()) {
    QString profileId = selectedProfile.value("id").toString();
    QString profileName = selectedProfile.value("name").toString();
    if (!profileId.isEmpty()) {
      data->minecraftProfile.id = profileId;
    }
    if (!profileName.isEmpty()) {
      data->minecraftProfile.name = profileName;
    }
    data->minecraftProfile.validity = Katabasis::Validity::Certain;

    QJsonArray properties = selectedProfile.value("properties").toArray();
    for (const auto &propVal : properties) {
      QJsonObject prop = propVal.toObject();
      if (prop.value("name").toString() == "textures") {
        QString b64 = prop.value("value").toString();
        QByteArray decoded = QByteArray::fromBase64(b64.toUtf8());
        QJsonDocument texDoc = QJsonDocument::fromJson(decoded);
        QJsonObject texRoot = texDoc.object();
        QJsonObject textures = texRoot.value("textures").toObject();
        QJsonObject skin = textures.value("SKIN").toObject();
        if (!skin.isEmpty()) {
          QString skinUrl = skin.value("url").toString();
          if (!skinUrl.isEmpty()) {
            data->minecraftProfile.skin.url = skinUrl;
            QJsonObject metadata = skin.value("metadata").toObject();
            QString model = metadata.value("model").toString();
            data->minecraftProfile.skin.variant =
                (model == "slim" ? "SLIM" : "CLASSIC");
          }
        }
        break;
      }
    }
  }
}

} // namespace

// YggdrasilLoginStep
YggdrasilLoginStep::YggdrasilLoginStep(AccountData *data, bool registerAccount)
    : AuthStep(data), m_registerAccount(registerAccount) {}
YggdrasilLoginStep::~YggdrasilLoginStep() noexcept = default;

QString YggdrasilLoginStep::describe() {
  return m_registerAccount
             ? tr("Creating account on skin synchronization service...")
             : tr("Logging in to skin synchronization service...");
}

void YggdrasilLoginStep::perform() {
  QString syncUrl = resolveSyncUrl(m_data);
  QUrl url = buildEndpointUrl(
      syncUrl, m_registerAccount ? "/register" : "/authenticate");

  if (!AccountData::isSecureSyncUrl(url)) {
    emit finished(AccountTaskState::STATE_FAILED_SOFT,
                  tr("Refusing insecure non-HTTPS authentication URL: %1")
                      .arg(url.toString()));
    return;
  }

  QJsonObject agent;
  agent["name"] = "Minecraft";
  agent["version"] = 1;

  QJsonObject body;
  body["agent"] = agent;
  QString username = m_data->syncUsername;
  if (username.isEmpty()) {
    username = m_data->minecraftProfile.name;
  }
  username = username.toLower();
  body["username"] = username;
  body["password"] = m_data->syncPassword;
  body["clientToken"] = ensureClientToken(m_data);
  body["requestUser"] = true;

  QNetworkRequest request(url);
  request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

  AuthRequest *requestor = new AuthRequest(this);
  connect(requestor, &AuthRequest::finished, this,
          &YggdrasilLoginStep::onRequestDone);
  requestor->post(request, QJsonDocument(body).toJson(QJsonDocument::Compact),
                  10000);
}

void YggdrasilLoginStep::onRequestDone(QNetworkReply::NetworkError error,
                                       QByteArray data,
                                       QList<QNetworkReply::RawHeaderPair>) {
  auto requestor = qobject_cast<AuthRequest *>(QObject::sender());
  requestor->deleteLater();

  if (error != QNetworkReply::NoError) {
    if (isTransientNetworkError(error) && !m_data->minecraftProfile.id.isEmpty() &&
        !m_registerAccount) {
      m_data->yggdrasilToken.token = "offline_fallback_token";
      m_data->yggdrasilToken.validity = Katabasis::Validity::Certain;
      emit finished(AccountTaskState::STATE_WORKING, "");
      return;
    }

    QJsonObject errObj = QJsonDocument::fromJson(data).object();
    QString serverMsg = errObj.value("errorMessage").toString();
    QString errorMsg;
    if (!serverMsg.isEmpty()) {
      errorMsg = serverMsg;
    } else if (error == QNetworkReply::ContentAccessDenied ||
               error == QNetworkReply::AuthenticationRequiredError) {
      errorMsg = tr("Invalid nickname or password.");
    } else {
      errorMsg = tr("Failed to authenticate with skin service: %1")
                     .arg(requestor->errorString_);
    }
    emit finished(AccountTaskState::STATE_FAILED_SOFT, errorMsg);
    return;
  }

  QJsonDocument doc = QJsonDocument::fromJson(data);
  QJsonObject root = doc.object();
  QString token = root.value("accessToken").toString();
  if (token.isEmpty()) {
    emit finished(AccountTaskState::STATE_FAILED_SOFT,
                  tr("Invalid nickname or password. Please check your "
                     "credentials and try again."));
    return;
  }

  applyYggdrasilAuthResponse(m_data, root);
  // Immediately wipe plaintext password from memory once authenticated
  AccountVault::secureWipe(m_data->syncPassword);

  emit finished(AccountTaskState::STATE_WORKING, "");
}

// YggdrasilRefreshStep
YggdrasilRefreshStep::YggdrasilRefreshStep(AccountData *data) : AuthStep(data) {}
YggdrasilRefreshStep::~YggdrasilRefreshStep() noexcept = default;

QString YggdrasilRefreshStep::describe() {
  return tr("Refreshing session with skin synchronization service...");
}

void YggdrasilRefreshStep::perform() {
  if (m_data->yggdrasilToken.token.isEmpty() ||
      m_data->yggdrasilToken.token == "0" ||
      m_data->yggdrasilToken.token == "offline_fallback_token") {
    emit finished(AccountTaskState::STATE_FAILED_SOFT,
                  tr("Session expired. Please log in again."));
    return;
  }

  QString syncUrl = resolveSyncUrl(m_data);
  QUrl url = buildEndpointUrl(syncUrl, "/refresh");

  if (!AccountData::isSecureSyncUrl(url)) {
    emit finished(AccountTaskState::STATE_FAILED_SOFT,
                  tr("Refusing insecure non-HTTPS refresh URL: %1")
                      .arg(url.toString()));
    return;
  }

  QJsonObject body;
  body["accessToken"] = m_data->yggdrasilToken.token;
  body["clientToken"] = ensureClientToken(m_data);
  body["requestUser"] = true;

  QNetworkRequest request(url);
  request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

  AuthRequest *requestor = new AuthRequest(this);
  connect(requestor, &AuthRequest::finished, this,
          &YggdrasilRefreshStep::onRequestDone);
  requestor->post(request, QJsonDocument(body).toJson(QJsonDocument::Compact),
                  10000);
}

void YggdrasilRefreshStep::onRequestDone(QNetworkReply::NetworkError error,
                                         QByteArray data,
                                         QList<QNetworkReply::RawHeaderPair>) {
  auto requestor = qobject_cast<AuthRequest *>(QObject::sender());
  requestor->deleteLater();

  if (error != QNetworkReply::NoError) {
    if (isTransientNetworkError(error) && !m_data->minecraftProfile.id.isEmpty()) {
      m_data->yggdrasilToken.token = "offline_fallback_token";
      m_data->yggdrasilToken.validity = Katabasis::Validity::Certain;
      emit finished(AccountTaskState::STATE_WORKING, "");
      return;
    }

    // Token revoked or expired on server -> clear token and require re-login
    if (error == QNetworkReply::ContentAccessDenied ||
        error == QNetworkReply::AuthenticationRequiredError) {
      m_data->yggdrasilToken.token.clear();
      m_data->yggdrasilToken.validity = Katabasis::Validity::None;
      m_data->accountState = AccountState::Expired;
      emit finished(AccountTaskState::STATE_FAILED_SOFT,
                    tr("Session expired or revoked. Please log in again."));
      return;
    }

    emit finished(AccountTaskState::STATE_FAILED_SOFT,
                  tr("Failed to refresh session: %1")
                      .arg(requestor->errorString_));
    return;
  }

  QJsonObject root = QJsonDocument::fromJson(data).object();
  if (root.value("accessToken").toString().isEmpty()) {
    emit finished(AccountTaskState::STATE_FAILED_SOFT,
                  tr("Invalid refresh response from server."));
    return;
  }

  applyYggdrasilAuthResponse(m_data, root);
  emit finished(AccountTaskState::STATE_WORKING, "");
}

// YggdrasilSetSkinStep
YggdrasilSetSkinStep::YggdrasilSetSkinStep(AccountData *data,
                                           Skins::Model model,
                                           QByteArray skinData)
    : AuthStep(data), m_model(model), m_skinData(skinData) {}
YggdrasilSetSkinStep::~YggdrasilSetSkinStep() noexcept = default;

QString YggdrasilSetSkinStep::describe() {
  return tr("Uploading skin to synchronization service...");
}

void YggdrasilSetSkinStep::perform() {
  QString syncUrl = resolveSyncUrl(m_data);

  if (m_data->yggdrasilToken.token.isEmpty() ||
      m_data->yggdrasilToken.token == "offline_fallback_token") {
    emit finished(AccountTaskState::STATE_FAILED_SOFT,
                  tr("Cannot upload skin while offline."));
    return;
  }

  QUrl url = buildEndpointUrl(syncUrl, "/minecraft/profile/skins");
  if (!AccountData::isSecureSyncUrl(url)) {
    emit finished(AccountTaskState::STATE_FAILED_SOFT,
                  tr("Refusing insecure non-HTTPS skin upload URL: %1")
                      .arg(url.toString()));
    return;
  }

  QNetworkRequest request(url);
  request.setRawHeader(
      "Authorization",
      QString("Bearer %1").arg(m_data->yggdrasilToken.token).toUtf8());

  if (m_skinData.isEmpty()) {
    AuthRequest *requestor = new AuthRequest(this);
    connect(requestor, &AuthRequest::finished, this,
            &YggdrasilSetSkinStep::onRequestDone);
    requestor->deleteResource(request);
  } else {
    QHttpMultiPart *multiPart =
        new QHttpMultiPart(QHttpMultiPart::FormDataType);
    QHttpPart skin;
    skin.setHeader(QNetworkRequest::ContentTypeHeader, "image/png");
    skin.setHeader(QNetworkRequest::ContentDispositionHeader,
                   "form-data; name=\"file\"; filename=\"skin.png\"");
    skin.setBody(m_skinData);

    QHttpPart model;
    model.setHeader(QNetworkRequest::ContentDispositionHeader,
                    "form-data; name=\"variant\"");
    model.setBody(m_model == Skins::Model::Slim ? "SLIM" : "CLASSIC");

    multiPart->append(skin);
    multiPart->append(model);

    AuthRequest *requestor = new AuthRequest(this);
    multiPart->setParent(requestor);
    connect(requestor, &AuthRequest::finished, this,
            &YggdrasilSetSkinStep::onRequestDone);
    requestor->post(request, multiPart);
  }
}

void YggdrasilSetSkinStep::onRequestDone(QNetworkReply::NetworkError error,
                                         QByteArray data,
                                         QList<QNetworkReply::RawHeaderPair>) {
  auto requestor = qobject_cast<AuthRequest *>(QObject::sender());
  requestor->deleteLater();

  qDebug() << "[SKIN_UPLOAD] onRequestDone error:" << error
           << "response size:" << data.size()
           << "response:" << QString::fromUtf8(data.left(500));

  if (error != QNetworkReply::NoError) {
    auto parsedError = MojangError::fromJSON(data, error);
    qWarning() << "[SKIN_UPLOAD] FAILED:" << parsedError.toString();
    emit finished(AccountTaskState::STATE_FAILED_SOFT,
                  tr("Failed to upload skin: %1").arg(parsedError.toString()));
    return;
  }
  qDebug() << "[SKIN_UPLOAD] SUCCESS! Updating local skin data...";

  m_data->minecraftProfile.skin.data = m_skinData;
  m_data->minecraftProfile.skin.variant =
      (m_model == Skins::Model::Slim ? "SLIM" : "CLASSIC");

  emit finished(AccountTaskState::STATE_WORKING, "");
}
