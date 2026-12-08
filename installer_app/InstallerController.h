#pragma once

#include <QObject>
#include <QString>

class InstallerController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString installPath READ installPath WRITE setInstallPath NOTIFY installPathChanged)
    Q_PROPERTY(bool createDesktopShortcut READ createDesktopShortcut WRITE setCreateDesktopShortcut NOTIFY createDesktopShortcutChanged)
    Q_PROPERTY(bool createStartMenuShortcut READ createStartMenuShortcut WRITE setCreateStartMenuShortcut NOTIFY createStartMenuShortcutChanged)
    Q_PROPERTY(bool launchAfterInstall READ launchAfterInstall WRITE setLaunchAfterInstall NOTIFY launchAfterInstallChanged)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(bool isInstalling READ isInstalling NOTIFY isInstallingChanged)
    Q_PROPERTY(bool isFinished READ isFinished NOTIFY isFinishedChanged)
    Q_PROPERTY(bool isUninstalling READ isUninstalling CONSTANT)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY errorTextChanged)
    Q_PROPERTY(QString availableSpaceText READ availableSpaceText NOTIFY installPathChanged)
    Q_PROPERTY(QString licenseText READ licenseText CONSTANT)

public:
    explicit InstallerController(bool uninstallMode, const QString& appVersion, QObject* parent = nullptr);

    QString version() const { return m_version; }
    QString installPath() const { return m_installPath; }
    void setInstallPath(const QString& path);

    bool createDesktopShortcut() const { return m_createDesktopShortcut; }
    void setCreateDesktopShortcut(bool v);

    bool createStartMenuShortcut() const { return m_createStartMenuShortcut; }
    void setCreateStartMenuShortcut(bool v);

    bool launchAfterInstall() const { return m_launchAfterInstall; }
    void setLaunchAfterInstall(bool v);

    QString language() const { return m_language; }
    void setLanguage(const QString& lang);

    bool isInstalling() const { return m_isInstalling; }
    bool isFinished() const { return m_isFinished; }
    bool isUninstalling() const { return m_isUninstalling; }
    double progress() const { return m_progress; }
    QString statusText() const { return m_statusText; }
    QString errorText() const { return m_errorText; }
    QString availableSpaceText() const;
    QString licenseText() const;

    Q_INVOKABLE void browseInstallPath();
    Q_INVOKABLE void startInstall();
    Q_INVOKABLE void startUninstall();
    Q_INVOKABLE void finishAndLaunch();

signals:
    void installPathChanged();
    void createDesktopShortcutChanged();
    void createStartMenuShortcutChanged();
    void launchAfterInstallChanged();
    void languageChanged();
    void isInstallingChanged();
    void isFinishedChanged();
    void progressChanged();
    void statusTextChanged();
    void errorTextChanged();

private:
    void setStatus(const QString& text, double prog);
    void setError(const QString& err);
    void runInstallWorker();
    void runUninstallWorker();
    QString loc(const QString& uk, const QString& en) const;

    QString m_version;
    QString m_installPath;
    bool m_createDesktopShortcut = true;
    bool m_createStartMenuShortcut = true;
    bool m_launchAfterInstall = true;
    QString m_language = QStringLiteral("uk");
    bool m_isInstalling = false;
    bool m_isFinished = false;
    bool m_isUninstalling = false;
    double m_progress = 0.0;
    QString m_statusText;
    QString m_errorText;
};
