/* Copyright 2013-2021 MultiMC Contributors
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

#include "UpdateChecker.h"
#include "Logger.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QVersionNumber>

#define API_VERSION 0
#define CHANLIST_FORMAT 0

#include "BuildConfig.h"
#include "sys.h"

namespace {

bool selectBestAssetForPlatform(const QJsonArray &assets, QString &outName,
                                QString &outUrl, qint64 &outSize) {
  struct Candidate {
    int priority = 999;
    QString name;
    QString url;
    qint64 size = 0;
  };
  QList<Candidate> candidates;

#ifdef Q_OS_WIN
  const bool isInstalled =
      QFileInfo::exists(QCoreApplication::applicationDirPath() + "/unins000.exe");
#elif defined(Q_OS_LINUX)
  const bool isAppImage = qEnvironmentVariableIsSet("APPIMAGE");
#endif

  for (const QJsonValue &val : assets) {
    QJsonObject asset = val.toObject();
    QString name = asset.value("name").toString();
    QString url = asset.value("browser_download_url").toString();
    qint64 size = asset.value("size").toVariant().toLongLong();
    if (name.isEmpty() || url.isEmpty())
      continue;

    const QString lower = name.toLower();
    int priority = 999;

#ifdef Q_OS_WIN
    if (lower.endsWith(".exe") &&
        (lower.contains("setup") || lower.contains("installer") ||
         lower.contains("werklauncher"))) {
      priority = isInstalled ? 1 : 2;
    } else if (lower.endsWith(".zip") &&
               (lower.contains("win") || lower.contains("werklauncher"))) {
      priority = isInstalled ? 2 : 1;
    }
#elif defined(Q_OS_MAC)
    if (lower.endsWith(".dmg")) {
      priority = 1;
    } else if (lower.endsWith(".zip") &&
               (lower.contains("mac") || lower.contains("osx") ||
                lower.contains("darwin"))) {
      priority = 2;
    }
#elif defined(Q_OS_LINUX)
    if (lower.endsWith(".appimage")) {
      priority = isAppImage ? 1 : 2;
    } else if (lower.endsWith(".deb")) {
      priority = isAppImage ? 2 : 1;
    } else if (lower.endsWith(".tar.gz") || lower.endsWith(".tar.xz")) {
      priority = 3;
    }
#endif

    if (priority < 999) {
      candidates.append({priority, name, url, size});
    }
  }

  if (candidates.isEmpty()) {
    return false;
  }

  std::sort(candidates.begin(), candidates.end(),
            [](const Candidate &a, const Candidate &b) {
              return a.priority < b.priority;
            });

  outName = candidates.first().name;
  outUrl = candidates.first().url;
  outSize = candidates.first().size;
  return true;
}

} // namespace

UpdateChecker::UpdateChecker(shared_qobject_ptr<QNetworkAccessManager> nam,
                             QString channelUrl, int currentBuild,
                             QString currentVersion) {
  m_network = nam;
  m_channelUrl = channelUrl;
  m_currentChannel = "develop";
  m_currentBuild = currentBuild;
  m_currentVersion = currentVersion.isEmpty()
                         ? BuildConfig.printableVersionString()
                         : currentVersion;
  m_isGitHubMode = m_channelUrl.contains("api.github.com", Qt::CaseInsensitive);
}

QString UpdateChecker::normalizeVersion(const QString &tag) {
  QString v = tag.trimmed();
  if (v.startsWith('v', Qt::CaseInsensitive)) {
    v.remove(0, 1);
  }
  return v;
}

bool UpdateChecker::isNewerVersion(const QString &remoteTag,
                                   const QString &currentVersion) {
  const QString remoteNorm = normalizeVersion(remoteTag);
  const QString currNorm = normalizeVersion(currentVersion);

  qsizetype remoteSuffixIdx = -1;
  QVersionNumber remoteVer =
      QVersionNumber::fromString(remoteNorm, &remoteSuffixIdx);

  qsizetype currSuffixIdx = -1;
  QVersionNumber currVer =
      QVersionNumber::fromString(currNorm, &currSuffixIdx);

  if (remoteVer.isNull() || currVer.isNull()) {
    return remoteNorm != currNorm && !remoteNorm.isEmpty();
  }

  const int cmp = QVersionNumber::compare(remoteVer, currVer);
  if (cmp > 0) {
    return true;
  }
  if (cmp < 0) {
    return false;
  }

  // Same numeric version: a stable release is newer than a pre-release (-dev, -beta, etc.),
  // but channel tags like -release or -stable are not pre-releases.
  auto isPreReleaseSuffix = [](const QString &norm, qsizetype idx) {
    if (idx < 0 || idx >= norm.size() || norm.at(idx) != '-') {
      return false;
    }
    const QString suffix = norm.mid(idx + 1).toLower();
    return suffix != "release" && suffix != "stable";
  };
  const bool remoteHasPre = isPreReleaseSuffix(remoteNorm, remoteSuffixIdx);
  const bool currHasPre = isPreReleaseSuffix(currNorm, currSuffixIdx);
  return !remoteHasPre && currHasPre;
}

QList<UpdateChecker::ChannelListEntry> UpdateChecker::getChannelList() const {
  return m_channels;
}

bool UpdateChecker::hasChannels() const { return !m_channels.isEmpty(); }

void UpdateChecker::checkForUpdate(bool notifyNoUpdate) {
  if (m_isGitHubMode) {
    qCDebug(L_UPDATER) << "Checking GitHub Releases for updates:" << m_channelUrl;
    if (m_updateChecking) {
      qCDebug(L_UPDATER)
          << "Ignoring update check request. Already checking for updates.";
      return;
    }

    m_updateChecking = true;
    indexData.clear();

    indexJob = new NetJob("GitHub Releases Update Check", m_network);
    auto dl = Net::Download::makeByteArray(QUrl(m_channelUrl), &indexData);
    dl->setHeader("Accept", "application/vnd.github+json");
    indexJob->addNetAction(dl);

    connect(indexJob.get(), &NetJob::succeeded, this,
            [this, notifyNoUpdate]() { gitHubCheckFinished(notifyNoUpdate); });
    connect(indexJob.get(), &NetJob::failed, this,
            [this, notifyNoUpdate](QString reason) {
              gitHubCheckFailed(reason, notifyNoUpdate);
            });
    indexJob->start();
    return;
  }

  qCDebug(L_UPDATER) << "Checking for updates.";
  QString updateChannel = "develop";

  // If the channel list hasn't loaded yet, load it and defer checking for
  // updates until later.
  if (!m_chanListLoaded) {
    qDebug() << "Channel list isn't loaded yet. Loading channel list and "
                "deferring update check.";
    m_checkUpdateWaiting = true;
    updateChanList(notifyNoUpdate);
    return;
  }

  if (m_updateChecking) {
    qCDebug(L_UPDATER)
        << "Ignoring update check request. Already checking for updates.";
    return;
  }

  // Find the desired channel within the channel list and get its repo URL.
  QString developUrl;
  m_newRepoUrl = "";
  for (ChannelListEntry entry : m_channels) {
    qCDebug(L_UPDATER) << "channelEntry = " << entry.id;
    if (entry.id == "develop") {
      developUrl = entry.url;
    }
    if (entry.id == updateChannel) {
      m_newRepoUrl = entry.url;
      qCDebug(L_UPDATER) << "is intended update channel: " << entry.id;
    }
    if (entry.id == m_currentChannel) {
      m_currentRepoUrl = entry.url;
      qCDebug(L_UPDATER) << "is current update channel: " << entry.id;
    }
  }

  qCDebug(L_UPDATER) << "m_repoUrl = " << m_newRepoUrl;

  if (m_newRepoUrl.isEmpty()) {
    qWarning() << "m_repoUrl was empty. defaulting to 'develop': "
               << developUrl;
    m_newRepoUrl = developUrl;
  }

  if (m_newRepoUrl.isEmpty()) {
    qCritical() << "failed to select any update repository for: "
                << updateChannel;
    emit updateCheckFailed();
    return;
  }

  m_updateChecking = true;

  QUrl indexUrl = QUrl(m_newRepoUrl).resolved(QUrl("index.json"));

  indexJob = new NetJob("GoUpdate Repository Index", m_network);
  indexJob->addNetAction(Net::Download::makeByteArray(indexUrl, &indexData));
  connect(indexJob.get(), &NetJob::succeeded, this,
          [this, notifyNoUpdate]() { updateCheckFinished(notifyNoUpdate); });
  connect(indexJob.get(), &NetJob::failed, this,
          &UpdateChecker::updateCheckFailed);
  indexJob->start();
}

void UpdateChecker::gitHubCheckFinished(bool notifyNoUpdate) {
  QJsonParseError jsonError;
  indexJob.reset();

  QJsonDocument doc = QJsonDocument::fromJson(indexData, &jsonError);
  indexData.clear();
  m_updateChecking = false;

  if (jsonError.error != QJsonParseError::NoError) {
    qWarning() << "Failed to parse GitHub releases JSON:"
               << jsonError.errorString();
    if (notifyNoUpdate) {
      emit updateCheckError(jsonError.errorString());
    }
    return;
  }

  QJsonObject latestRelease;
  if (doc.isArray()) {
    const QJsonArray releases = doc.array();
    QString bestTag;
    for (const QJsonValue &val : releases) {
      QJsonObject obj = val.toObject();
      if (obj.value("draft").toBool() || obj.value("prerelease").toBool()) {
        continue;
      }
      const QString candidateTag = obj.value("tag_name").toString();
      if (candidateTag.isEmpty()) {
        continue;
      }
      if (latestRelease.isEmpty() || isNewerVersion(candidateTag, bestTag)) {
        latestRelease = obj;
        bestTag = candidateTag;
      }
    }
  } else if (doc.isObject()) {
    QJsonObject obj = doc.object();
    if (!obj.value("draft").toBool() && !obj.value("prerelease").toBool() &&
        obj.contains("tag_name")) {
      latestRelease = obj;
    }
  }

  if (latestRelease.isEmpty()) {
    qCDebug(L_UPDATER) << "No published stable GitHub releases found yet.";
    if (notifyNoUpdate) {
      emit noUpdateFound();
    }
    return;
  }

  const QString tagName = latestRelease.value("tag_name").toString();
  const QString normalizedNewVer = normalizeVersion(tagName);
  qCDebug(L_UPDATER) << "Latest GitHub release:" << tagName
                     << "| Current version:" << m_currentVersion;

  if (!isNewerVersion(tagName, m_currentVersion)) {
    if (notifyNoUpdate) {
      emit noUpdateFound();
    }
    return;
  }

  GoUpdate::Status status;
  status.updateAvailable = true;
  status.isGitHubRelease = true;
  status.currentVersion = m_currentVersion;
  status.newVersion = normalizedNewVer;
  status.releaseTitle = latestRelease.value("name").toString();
  if (status.releaseTitle.isEmpty()) {
    status.releaseTitle = tagName;
  }
  status.releaseNotes = latestRelease.value("body").toString();
  status.releaseHtmlUrl = latestRelease.value("html_url").toString();

  selectBestAssetForPlatform(latestRelease.value("assets").toArray(),
                             status.assetName, status.assetDownloadUrl,
                             status.assetSize);

  qCDebug(L_UPDATER) << "Update available:" << status.newVersion
                     << "| Asset:" << status.assetName
                     << "| URL:" << status.assetDownloadUrl;
  emit updateAvailable(status);
}

void UpdateChecker::gitHubCheckFailed(QString reason, bool notifyNoUpdate) {
  indexJob.reset();
  indexData.clear();
  m_updateChecking = false;
  qWarning() << "GitHub update check failed:" << reason;
  if (notifyNoUpdate) {
    emit updateCheckError(reason);
  }
}

void UpdateChecker::updateCheckFinished(bool notifyNoUpdate) {
  qCDebug(L_UPDATER)
      << "Finished downloading repo index. Checking for new versions.";

  QJsonParseError jsonError;
  indexJob.reset();

  QJsonDocument jsonDoc = QJsonDocument::fromJson(indexData, &jsonError);
  indexData.clear();
  if (jsonError.error != QJsonParseError::NoError || !jsonDoc.isObject()) {
    qCritical() << "Failed to parse GoUpdate repository index. JSON error"
                << jsonError.errorString() << "at offset" << jsonError.offset;
    m_updateChecking = false;
    return;
  }

  QJsonObject object = jsonDoc.object();

  bool success = false;
  int apiVersion = object.value("ApiVersion").toVariant().toInt(&success);
  if (apiVersion != API_VERSION || !success) {
    qCritical()
        << "Failed to check for updates. API version mismatch. We're using"
        << API_VERSION << "server has" << apiVersion;
    m_updateChecking = false;
    return;
  }

  qCDebug(L_UPDATER) << "Processing repository version list.";
  QJsonObject newestVersion;
  QJsonArray versions = object.value("Versions").toArray();
  for (QJsonValue versionVal : versions) {
    QJsonObject version = versionVal.toObject();
    if (newestVersion.value("Id").toVariant().toInt() <
        version.value("Id").toVariant().toInt()) {
      newestVersion = version;
    }
  }

  // We've got the version with the greatest ID number. Now compare it to our
  // current build number and update if they're different.
  int newBuildNumber = newestVersion.value("Id").toVariant().toInt();
  if (newBuildNumber != m_currentBuild) {
    qCDebug(L_UPDATER) << "Found newer version with ID" << newBuildNumber;
    // Update!
    GoUpdate::Status updateStatus;
    updateStatus.updateAvailable = true;
    updateStatus.currentVersionId = m_currentBuild;
    updateStatus.currentRepoUrl = m_currentRepoUrl;
    updateStatus.newVersionId = newBuildNumber;
    updateStatus.newRepoUrl = m_newRepoUrl;
    emit updateAvailable(updateStatus);
  } else if (notifyNoUpdate) {
    emit noUpdateFound();
  }
  m_updateChecking = false;
}

void UpdateChecker::updateCheckFailed() {
  indexJob.reset();
  m_updateChecking = false;
  qCritical() << "Update check failed for reasons unknown.";
}

void UpdateChecker::updateChanList(bool notifyNoUpdate) {
  qCDebug(L_UPDATER) << "Loading the channel list.";

  if (m_chanListLoading) {
    qCDebug(L_UPDATER)
        << "Ignoring channel list update request. Already grabbing "
        << "channel list.";
    return;
  }

  m_chanListLoading = true;
  chanListJob = new NetJob("Update System Channel List", m_network);
  chanListJob->addNetAction(
      Net::Download::makeByteArray(QUrl(m_channelUrl), &chanlistData));
  connect(
      chanListJob.get(), &NetJob::succeeded, this,
      [this, notifyNoUpdate]() { chanListDownloadFinished(notifyNoUpdate); });
  connect(chanListJob.get(), &NetJob::failed, this,
          &UpdateChecker::chanListDownloadFailed);
  chanListJob->start();
}

void UpdateChecker::chanListDownloadFinished(bool notifyNoUpdate) {
  qCDebug(L_UPDATER) << "UpdateChecker::chanListDownloadFinished"
                     << chanlistData.size() << "bytes downloaded.";
  chanListJob.reset();

  QJsonParseError jsonError;
  QJsonDocument jsonDoc = QJsonDocument::fromJson(chanlistData, &jsonError);
  chanlistData.clear();
  if (jsonError.error != QJsonParseError::NoError) {
    qCritical() << "Failed to parse channel list JSON:"
                << jsonError.errorString() << "at" << jsonError.offset;
    m_chanListLoading = false;
    return;
  }

  QJsonObject object = jsonDoc.object();

  bool success = false;
  int formatVersion =
      object.value("format_version").toVariant().toInt(&success);
  if (formatVersion != CHANLIST_FORMAT || !success) {
    qCCritical(L_UPDATER)
        << "Failed to check for updates. Channel list format version "
           "mismatch. We're using"
        << CHANLIST_FORMAT << "server has" << formatVersion;
    m_chanListLoading = false;
    return;
  }

  // Load channels into a temporary array.
  QList<ChannelListEntry> loadedChannels;
  QJsonArray channelArray = object.value("channels").toArray();
  for (QJsonValue chanVal : channelArray) {
    QJsonObject channelObj = chanVal.toObject();
    ChannelListEntry entry{
        channelObj.value("id").toVariant().toString(),
        channelObj.value("name").toVariant().toString(),
        channelObj.value("description").toVariant().toString(),
        channelObj.value("url").toVariant().toString()};
    if (entry.id.isEmpty() || entry.name.isEmpty() || entry.url.isEmpty()) {
      qCritical()
          << "Channel list entry with empty ID, name, or URL. Skipping.";
      continue;
    }
    loadedChannels.append(entry);
  }

  m_channels.swap(loadedChannels);

  m_chanListLoading = false;
  m_chanListLoaded = true;
  qCDebug(L_UPDATER) << "Successfully loaded UpdateChecker channel list.";

  if (m_checkUpdateWaiting) {
    checkForUpdate(notifyNoUpdate);
  }

  emit channelListLoaded();
}

void UpdateChecker::chanListDownloadFailed(QString reason) {
  m_chanListLoading = false;
  qCritical() << QString("Failed to download channel list: %1").arg(reason);
  emit channelListLoaded();
}
