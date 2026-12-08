#include "InstallerController.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QThread>

#include <quazip.h>
#include <quazipfile.h>

#ifdef Q_OS_WIN
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <tlhelp32.h>
#endif

namespace {

#ifdef Q_OS_WIN
void terminateRunningWerkLauncher()
{
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return;

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"WerkLauncher.exe") == 0) {
                HANDLE proc = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pe.th32ProcessID);
                if (proc) {
                    TerminateProcess(proc, 0);
                    WaitForSingleObject(proc, 3000);
                    CloseHandle(proc);
                }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

bool createShortcut(const QString& linkPath, const QString& targetPath, const QString& workingDir, const QString& iconPath, const QString& description)
{
    QFileInfo(linkPath).dir().mkpath(QStringLiteral("."));
    HRESULT hrCo = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IShellLinkW* psl = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&psl));
    if (FAILED(hr) || !psl) {
        if (SUCCEEDED(hrCo)) CoUninitialize();
        return false;
    }

    psl->SetPath(reinterpret_cast<const wchar_t*>(QDir::toNativeSeparators(targetPath).utf16()));
    psl->SetWorkingDirectory(reinterpret_cast<const wchar_t*>(QDir::toNativeSeparators(workingDir).utf16()));
    psl->SetDescription(reinterpret_cast<const wchar_t*>(description.utf16()));
    if (!iconPath.isEmpty()) {
        psl->SetIconLocation(reinterpret_cast<const wchar_t*>(QDir::toNativeSeparators(iconPath).utf16()), 0);
    }

    IPersistFile* ppf = nullptr;
    hr = psl->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&ppf));
    bool ok = false;
    if (SUCCEEDED(hr) && ppf) {
        ok = SUCCEEDED(ppf->Save(reinterpret_cast<const wchar_t*>(QDir::toNativeSeparators(linkPath).utf16()), TRUE));
        ppf->Release();
    }
    psl->Release();
    if (SUCCEEDED(hrCo)) CoUninitialize();
    return ok;
}
#endif

} // namespace

InstallerController::InstallerController(bool uninstallMode, const QString& appVersion, QObject* parent)
    : QObject(parent)
    , m_version(appVersion)
    , m_isUninstalling(uninstallMode)
{
    if (m_isUninstalling) {
        m_installPath = QCoreApplication::applicationDirPath();
    } else {
        QString localAppData = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        if (localAppData.isEmpty()) {
            localAppData = QDir::homePath() + QStringLiteral("/AppData/Local");
        }
        m_installPath = QDir::toNativeSeparators(localAppData + QStringLiteral("/Programs/WerkLauncher"));
    }
}

QString InstallerController::loc(const QString& uk, const QString& en) const
{
    return m_language == QStringLiteral("uk") ? uk : en;
}

void InstallerController::setInstallPath(const QString& path)
{
    QString native = QDir::toNativeSeparators(path.trimmed());
    if (m_installPath != native) {
        m_installPath = native;
        emit installPathChanged();
    }
}

void InstallerController::setCreateDesktopShortcut(bool v)
{
    if (m_createDesktopShortcut != v) {
        m_createDesktopShortcut = v;
        emit createDesktopShortcutChanged();
    }
}

void InstallerController::setCreateStartMenuShortcut(bool v)
{
    if (m_createStartMenuShortcut != v) {
        m_createStartMenuShortcut = v;
        emit createStartMenuShortcutChanged();
    }
}

void InstallerController::setLaunchAfterInstall(bool v)
{
    if (m_launchAfterInstall != v) {
        m_launchAfterInstall = v;
        emit launchAfterInstallChanged();
    }
}

void InstallerController::setLanguage(const QString& lang)
{
    if (m_language != lang) {
        m_language = lang;
        emit languageChanged();
        emit installPathChanged();
    }
}

QString InstallerController::availableSpaceText() const
{
    QDir checkDir(m_installPath);
    while (!checkDir.exists() && checkDir.cdUp()) {}
    QStorageInfo storage(checkDir);
    if (!storage.isValid()) {
        return QString();
    }
    double gb = static_cast<double>(storage.bytesAvailable()) / (1024.0 * 1024.0 * 1024.0);
    return loc(QStringLiteral("Доступно на диску: %1 ГБ").arg(gb, 0, 'f', 1),
               QStringLiteral("Available disk space: %1 GB").arg(gb, 0, 'f', 1));
}

QString InstallerController::licenseText() const
{
    QFile f(QStringLiteral(":/installer/license.txt"));
    if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString::fromUtf8(f.readAll());
    }
    return QStringLiteral("GPL-3.0-only License");
}

void InstallerController::browseInstallPath()
{
    QString picked = QFileDialog::getExistingDirectory(
        nullptr,
        loc(QStringLiteral("Виберіть теку для встановлення"), QStringLiteral("Select Installation Folder")),
        m_installPath
    );
    if (picked.isEmpty())
        return;

    QString clean = QDir::cleanPath(picked);
    if (!clean.endsWith(QStringLiteral("WerkLauncher"), Qt::CaseInsensitive)) {
        clean = QDir(clean).filePath(QStringLiteral("WerkLauncher"));
    }
    setInstallPath(clean);
}

void InstallerController::setStatus(const QString& text, double prog)
{
    QMetaObject::invokeMethod(this, [this, text, prog]() {
        m_statusText = text;
        m_progress = prog;
        emit statusTextChanged();
        emit progressChanged();
    }, Qt::QueuedConnection);
}

void InstallerController::setError(const QString& err)
{
    QMetaObject::invokeMethod(this, [this, err]() {
        m_errorText = err;
        m_isInstalling = false;
        emit errorTextChanged();
        emit isInstallingChanged();
    }, Qt::QueuedConnection);
}

void InstallerController::startInstall()
{
    if (m_isInstalling)
        return;

    m_errorText.clear();
    emit errorTextChanged();

    m_isInstalling = true;
    m_isFinished = false;
    m_progress = 0.0;
    m_statusText = loc(QStringLiteral("Підготовка до встановлення..."), QStringLiteral("Preparing installation..."));
    emit isInstallingChanged();
    emit isFinishedChanged();
    emit progressChanged();
    emit statusTextChanged();

    QThread* worker = QThread::create([this]() { runInstallWorker(); });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

void InstallerController::runInstallWorker()
{
    const QString targetDir = QDir::cleanPath(m_installPath);
    if (targetDir.isEmpty()) {
        setError(loc(QStringLiteral("Вкажіть коректний шлях встановлення."), QStringLiteral("Please specify a valid installation path.")));
        return;
    }

#ifdef Q_OS_WIN
    setStatus(loc(QStringLiteral("Перевірка запущених процесів..."), QStringLiteral("Checking running processes...")), 0.03);
    terminateRunningWerkLauncher();
#endif

    QDir dir;
    if (!dir.mkpath(targetDir)) {
        setError(loc(QStringLiteral("Не вдалося створити теку: %1").arg(targetDir),
                     QStringLiteral("Failed to create folder: %1").arg(targetDir)));
        return;
    }

    const QString payloadZipPath = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("payload.zip"));
    if (!QFileInfo::exists(payloadZipPath)) {
        setError(loc(QStringLiteral("Архів встановлення (payload.zip) не знайдено."),
                     QStringLiteral("Installation archive (payload.zip) not found.")));
        return;
    }

    QuaZip zip(payloadZipPath);
    if (!zip.open(QuaZip::mdUnzip)) {
        setError(loc(QStringLiteral("Не вдалося відкрити архів встановлення."),
                     QStringLiteral("Failed to open installation archive.")));
        return;
    }

    const int totalEntries = qMax(1, zip.getEntriesCount());
    int processed = 0;

    QuaZipFile zipFile(&zip);
    for (bool more = zip.goToFirstFile(); more; more = zip.goToNextFile()) {
        QString relName = zip.getCurrentFileName();
        ++processed;

        if (relName.isEmpty() || relName.contains(QStringLiteral("..")))
            continue;

        const QString outPath = QDir(targetDir).filePath(relName);
        if (relName.endsWith(QLatin1Char('/')) || relName.endsWith(QLatin1Char('\\'))) {
            dir.mkpath(outPath);
            continue;
        }

        QFileInfo(outPath).dir().mkpath(QStringLiteral("."));

        if (!zipFile.open(QIODevice::ReadOnly)) {
            zip.close();
            setError(loc(QStringLiteral("Помилка читання з архіву: %1").arg(relName),
                         QStringLiteral("Error reading from archive: %1").arg(relName)));
            return;
        }

        QFile outFile(outPath);
        if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            zipFile.close();
            zip.close();
            setError(loc(QStringLiteral("Не вдалося записати файл: %1").arg(outPath),
                         QStringLiteral("Failed to write file: %1").arg(outPath)));
            return;
        }

        QByteArray buf;
        buf.resize(65536);
        while (!zipFile.atEnd()) {
            qint64 n = zipFile.read(buf.data(), buf.size());
            if (n > 0) {
                outFile.write(buf.constData(), n);
            } else if (n < 0) {
                break;
            }
        }
        outFile.close();
        zipFile.close();

        if (processed % 5 == 0 || processed == totalEntries) {
            double prog = 0.05 + 0.85 * (static_cast<double>(processed) / totalEntries);
            QString shortName = QFileInfo(relName).fileName();
            setStatus(loc(QStringLiteral("Розпакування: %1").arg(shortName),
                          QStringLiteral("Extracting: %1").arg(shortName)),
                      prog);
        }
    }
    zip.close();

    setStatus(loc(QStringLiteral("Встановлення деінсталятора..."), QStringLiteral("Installing uninstaller...")), 0.92);
    const QString uninstallerPath = QDir(targetDir).filePath(QStringLiteral("Uninstall.exe"));
    QFile::remove(uninstallerPath);
    QFile::copy(QCoreApplication::applicationFilePath(), uninstallerPath);

    const QString exePath = QDir(targetDir).filePath(QStringLiteral("WerkLauncher.exe"));
    const QString iconPath = QDir(targetDir).filePath(QStringLiteral("branding/WerkLauncher.ico"));
    const QString effectiveIcon = QFileInfo::exists(iconPath) ? iconPath : exePath;

#ifdef Q_OS_WIN
    setStatus(loc(QStringLiteral("Створення ярликів..."), QStringLiteral("Creating shortcuts...")), 0.96);

    if (m_createDesktopShortcut) {
        QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
        if (!desktop.isEmpty()) {
            createShortcut(QDir(desktop).filePath(QStringLiteral("WerkLauncher.lnk")),
                           exePath, targetDir, effectiveIcon, QStringLiteral("WerkLauncher"));
        }
    }

    if (m_createStartMenuShortcut) {
        QString startMenu = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation);
        if (!startMenu.isEmpty()) {
            QString menuFolder = QDir(startMenu).filePath(QStringLiteral("WerkLauncher"));
            createShortcut(QDir(menuFolder).filePath(QStringLiteral("WerkLauncher.lnk")),
                           exePath, targetDir, effectiveIcon, QStringLiteral("WerkLauncher"));
            createShortcut(QDir(menuFolder).filePath(QStringLiteral("Uninstall WerkLauncher.lnk")),
                           uninstallerPath, targetDir, effectiveIcon, QStringLiteral("Uninstall WerkLauncher"));
        }
    }

    setStatus(loc(QStringLiteral("Реєстрація в системі..."), QStringLiteral("Registering application...")), 0.98);
    QSettings reg(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\WerkLauncher"),
                  QSettings::NativeFormat);
    reg.setValue(QStringLiteral("DisplayName"), QStringLiteral("WerkLauncher"));
    reg.setValue(QStringLiteral("DisplayVersion"), m_version);
    reg.setValue(QStringLiteral("Publisher"), QStringLiteral("Vorwerkua Studio"));
    reg.setValue(QStringLiteral("DisplayIcon"), QDir::toNativeSeparators(effectiveIcon));
    reg.setValue(QStringLiteral("InstallLocation"), QDir::toNativeSeparators(targetDir));
    reg.setValue(QStringLiteral("UninstallString"), QStringLiteral("\"%1\" --uninstall").arg(QDir::toNativeSeparators(uninstallerPath)));
    reg.setValue(QStringLiteral("NoModify"), 1);
    reg.setValue(QStringLiteral("NoRepair"), 1);
#endif

    QMetaObject::invokeMethod(this, [this]() {
        m_progress = 1.0;
        m_statusText = loc(QStringLiteral("Встановлення завершено!"), QStringLiteral("Installation completed!"));
        m_isInstalling = false;
        m_isFinished = true;
        emit progressChanged();
        emit statusTextChanged();
        emit isInstallingChanged();
        emit isFinishedChanged();
    }, Qt::QueuedConnection);
}

void InstallerController::startUninstall()
{
    if (m_isInstalling)
        return;

    m_isInstalling = true;
    m_isFinished = false;
    m_progress = 0.1;
    m_statusText = loc(QStringLiteral("Видалення WerkLauncher..."), QStringLiteral("Uninstalling WerkLauncher..."));
    emit isInstallingChanged();
    emit isFinishedChanged();
    emit progressChanged();
    emit statusTextChanged();

    QThread* worker = QThread::create([this]() { runUninstallWorker(); });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

void InstallerController::runUninstallWorker()
{
#ifdef Q_OS_WIN
    terminateRunningWerkLauncher();

    setStatus(loc(QStringLiteral("Видалення ярликів..."), QStringLiteral("Removing shortcuts...")), 0.35);
    QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if (!desktop.isEmpty()) {
        QFile::remove(QDir(desktop).filePath(QStringLiteral("WerkLauncher.lnk")));
    }
    QString startMenu = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation);
    if (!startMenu.isEmpty()) {
        QDir(QDir(startMenu).filePath(QStringLiteral("WerkLauncher"))).removeRecursively();
    }

    setStatus(loc(QStringLiteral("Очищення реєстру..."), QStringLiteral("Cleaning registry...")), 0.65);
    QSettings reg(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall"),
                  QSettings::NativeFormat);
    reg.remove(QStringLiteral("WerkLauncher"));

    setStatus(loc(QStringLiteral("Видалення файлів..."), QStringLiteral("Removing files...")), 0.85);
    // Remove all files except ourselves while running; schedule folder wipe on exit
    QDir dir(m_installPath);
    const QString selfPath = QFileInfo(QCoreApplication::applicationFilePath()).canonicalFilePath();
    QDirIterator it(m_installPath, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QString file = it.next();
        if (QFileInfo(file).canonicalFilePath() != selfPath) {
            QFile::remove(file);
        }
    }

    QString nativeDir = QDir::toNativeSeparators(m_installPath);
    QProcess::startDetached(QStringLiteral("cmd.exe"),
                            { QStringLiteral("/c"),
                              QStringLiteral("ping 127.0.0.1 -n 3 > nul & rmdir /s /q \"%1\"").arg(nativeDir) });
#endif

    QMetaObject::invokeMethod(this, [this]() {
        m_progress = 1.0;
        m_statusText = loc(QStringLiteral("WerkLauncher видалено."), QStringLiteral("WerkLauncher has been uninstalled."));
        m_isInstalling = false;
        m_isFinished = true;
        emit progressChanged();
        emit statusTextChanged();
        emit isInstallingChanged();
        emit isFinishedChanged();
    }, Qt::QueuedConnection);
}

void InstallerController::finishAndLaunch()
{
    if (!m_isUninstalling && m_launchAfterInstall) {
        const QString exePath = QDir(QDir::cleanPath(m_installPath)).filePath(QStringLiteral("WerkLauncher.exe"));
        if (QFileInfo::exists(exePath)) {
            QProcess::startDetached(exePath, {}, QDir::cleanPath(m_installPath));
        }
    }
    QCoreApplication::quit();
}
