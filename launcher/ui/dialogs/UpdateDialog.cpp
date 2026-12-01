#include "UpdateDialog.h"

#include <QDebug>
#include <QLabel>
#include <QQuickWidget>
#include <QRegularExpression>
#include <QTextDocument>
#include <QUrl>
#include <QVBoxLayout>

#include "Application.h"
#include "BuildConfig.h"
#include "Json.h"
#include "settings/SettingsObject.h"
#include "ui/GuiUtil.h"
#include "ui/widgets/CustomTitleBar.h"

namespace {
QString reprocessCommits(QByteArray json) {
  try {
    QString result;
    auto document = Json::requireDocument(json);
    auto rootobject = Json::requireObject(document);
    auto commitarray = Json::requireArray(rootobject, "commits");
    result += "<table cellspacing=0 cellpadding=2 style='border-width: 1px; border-style: solid'>";
    for (int i = commitarray.size() - 1; i >= 0; i--) {
      const auto &commitval = commitarray[i];
      auto commitobj = Json::requireValueObject(commitval);
      auto parents_info = Json::ensureArray(commitobj, "parents");
      if (parents_info.size() > 1) {
        continue;
      }
      auto commit_url = Json::requireString(commitobj, "html_url");
      auto commit_info = Json::requireObject(commitobj, "commit");
      auto commit_message = Json::requireString(commit_info, "message");
      auto lines = commit_message.split('\n');
      QRegularExpression regexp("(?<prefix>(GH-(?<issuenr>[0-9]+))|(NOISSUE)|(SCRATCH))? *(?<rest>.*) *");
      auto match = regexp.match(lines.takeFirst(), 0, QRegularExpression::NormalMatch);
      auto issuenr = match.captured("issuenr");
      auto rest = match.captured("rest");

      result += "<tr>";
      result += "<td valign=top>";
      if (!issuenr.isEmpty()) {
        result += QString("<a href=\"%1/issues/%2\">GH-%2</a>").arg(BuildConfig.LAUNCHER_GIT, issuenr);
      }
      result += "</td>";
      result += "<td>";
      result += QString("<a href=\"%1\">%2</a>").arg(commit_url, rest.toHtmlEscaped());
      result += "</td>";
      result += "</tr>";
    }
    result += "</table>";
    return result;
  } catch (const JSONValidationError &e) {
    qCritical() << "Failed to parse update changelog JSON:" << e.cause();
    return QString();
  }
}

QString formatSizeMb(qint64 bytes) {
  if (bytes <= 0)
    return QString();
  const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
  return QString::number(mb, 'f', 1) + " MB";
}
} // namespace

UpdateDialog::UpdateDialog(bool hasUpdate, QWidget *parent)
    : QDialog(parent), m_hasUpdate(hasUpdate) {
  initUi();
}

UpdateDialog::UpdateDialog(const GoUpdate::Status &status, QWidget *parent)
    : QDialog(parent), m_hasUpdate(status.updateAvailable), m_status(status) {
  initUi();
}

void UpdateDialog::initUi() {
  setWindowFlags(Qt::FramelessWindowHint | windowFlags());
  setWindowTitle(tr("Update"));
  resize(580, 520);

  auto *mainLayout = new QVBoxLayout(this);
  mainLayout->setContentsMargins(0, 0, 0, 0);
  mainLayout->setSpacing(0);

  auto *titleBar = new CustomTitleBar(this);
  titleBar->setTitle(tr("Update"));
  mainLayout->addWidget(titleBar);

  m_changelogHtml = tr("<center><h3>Loading changelog...</h3></center>");

  auto *qmlWidget = GuiUtil::createQuickWidget(this);
  qmlWidget->setObjectName(QStringLiteral("updateDialogQml"));
  qmlWidget->setResizeMode(QQuickWidget::SizeRootObjectToView);
  qmlWidget->setInitialProperties(
      {{QStringLiteral("dialogController"),
        QVariant::fromValue(static_cast<QObject *>(this))}});

  connect(qmlWidget, &QQuickWidget::statusChanged, this,
          [qmlWidget](QQuickWidget::Status status) {
            if (status == QQuickWidget::Error) {
              for (const auto &err : qmlWidget->errors()) {
                qCritical() << "UpdateDialog QML error:" << err.toString();
              }
            }
          });

  qmlWidget->setSource(QUrl(QStringLiteral("qrc:/qml/UpdateDialog.qml")));
  mainLayout->addWidget(qmlWidget);

  loadChangelog();
  GuiUtil::fitWindowToAvailableScreen(this, size());
}

UpdateDialog::~UpdateDialog() = default;

QString UpdateDialog::headerText() const {
  if (m_hasUpdate) {
    if (m_status.isGitHubRelease && !m_status.newVersion.isEmpty()) {
      return tr("New update for %1 is available: %2 → %3")
          .arg(BuildConfig.LAUNCHER_DISPLAYNAME,
               BuildConfig.printableVersionString(), m_status.newVersion);
    }
    return tr("A new update for %1 is available!")
        .arg(BuildConfig.LAUNCHER_DISPLAYNAME);
  }
  return tr("You are running the latest version (%1).")
      .arg(BuildConfig.printableVersionString());
}

void UpdateDialog::loadChangelog() {
  if (!m_hasUpdate) {
    const QString releasesUrl = BuildConfig.LAUNCHER_GIT + "/releases";
    m_changelogHtml =
        QString("<p>%1</p><p><a href=\"%2\">%2</a></p>")
            .arg(tr("All releases and changelogs are published on GitHub:"),
                 releasesUrl.toHtmlEscaped());
    emit changelogHtmlChanged();
    return;
  }

  if (m_status.isGitHubRelease) {
    m_changelogType = CHANGELOG_MARKDOWN;
    QString html;
    if (!m_status.releaseTitle.isEmpty()) {
      const QString titleEscaped = m_status.releaseTitle.toHtmlEscaped();
      if (!m_status.releaseHtmlUrl.isEmpty()) {
        html += QString("<h3 style='margin-top:0'><a href=\"%1\">%2</a></h3>")
                    .arg(m_status.releaseHtmlUrl.toHtmlEscaped(), titleEscaped);
      } else {
        html += QString("<h3 style='margin-top:0'>%1</h3>").arg(titleEscaped);
      }
    }

    if (!m_status.assetName.isEmpty()) {
      const QString sizeStr = formatSizeMb(m_status.assetSize);
      html += QString("<p style='opacity:0.8'><b>%1</b>: %2%3</p>")
                  .arg(tr("Package"), m_status.assetName.toHtmlEscaped(),
                       sizeStr.isEmpty() ? QString()
                                         : QString(" (%1)").arg(sizeStr));
    }

    if (!m_status.releaseNotes.trimmed().isEmpty()) {
      QTextDocument doc;
      doc.setMarkdown(m_status.releaseNotes);
      html += doc.toHtml();
    } else {
      html += QString("<p>%1</p>")
                  .arg(tr("No release notes provided for this version."));
    }

    m_changelogHtml = html;
    emit changelogHtmlChanged();
    return;
  }

  // Legacy GoUpdate fallback
  dljob = new NetJob("Changelog", APPLICATION->network());
  QString url = QString("%1/compare/%2...main")
                    .arg(BuildConfig.LAUNCHER_GIT, BuildConfig.GIT_COMMIT);
  m_changelogType = CHANGELOG_COMMITS;
  dljob->addNetAction(Net::Download::makeByteArray(QUrl(url), &changelogData));
  connect(dljob.get(), &NetJob::succeeded, this, &UpdateDialog::changelogLoaded);
  connect(dljob.get(), &NetJob::failed, this, &UpdateDialog::changelogFailed);
  dljob->start();
}

void UpdateDialog::changelogLoaded() {
  QString result = reprocessCommits(changelogData);
  if (result.isEmpty()) {
    result = tr("<center><h3>No commits found.</h3></center>");
  }
  m_changelogHtml = result;
  emit changelogHtmlChanged();
  dljob.reset();
}

void UpdateDialog::changelogFailed(QString reason) {
  m_changelogHtml =
      tr("<center><h3>Failed to load changelog: %1</h3></center>").arg(reason);
  emit changelogHtmlChanged();
  dljob.reset();
}

void UpdateDialog::updateNow() { done(UPDATE_NOW); }

void UpdateDialog::updateLater() { done(UPDATE_LATER); }

void UpdateDialog::closeEvent(QCloseEvent *event) {
  APPLICATION->settings()->set("UpdateDialogGeometry",
                               saveGeometry().toBase64());
  QDialog::closeEvent(event);
}
