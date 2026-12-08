#include "InstallerController.h"

#include <QApplication>
#include <QFileInfo>
#include <QFontDatabase>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

#ifndef WERK_INSTALLER_VERSION
#define WERK_INSTALLER_VERSION "1.1.28"
#endif

int main(int argc, char* argv[])
{
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("Vorwerkua Studio"));
    app.setApplicationName(QStringLiteral("WerkLauncher Setup"));
    app.setWindowIcon(QIcon(QStringLiteral(":/installer/logo.ico")));

    // Load bundled Inter & Unbounded fonts (same as WerkLauncher)
    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/Inter.ttf"));
    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/Unbounded.ttf"));

    bool uninstallMode = false;
    for (int i = 1; i < argc; ++i) {
        if (QString::fromLocal8Bit(argv[i]).compare(QStringLiteral("--uninstall"), Qt::CaseInsensitive) == 0) {
            uninstallMode = true;
        }
    }
    if (!uninstallMode) {
        const QString exeName = QFileInfo(app.applicationFilePath()).fileName();
        if (exeName.contains(QStringLiteral("Uninstall"), Qt::CaseInsensitive)) {
            uninstallMode = true;
        }
    }

    InstallerController controller(uninstallMode, QStringLiteral(WERK_INSTALLER_VERSION));

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("installer"), &controller);
    engine.load(QUrl(QStringLiteral("qrc:/installer/qml/InstallerWindow.qml")));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }

    return app.exec();
}
