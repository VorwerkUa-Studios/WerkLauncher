#include "MainWindow.h"
#include "ui/GuiUtil.h"
#ifdef Q_OS_WIN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <shellapi.h>
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "shell32.lib")
#endif

#include <QtCore/QDir>

#include <QtCore/QFileInfo>
#include <QtCore/QStandardPaths>

#include <QtCore/QUrl>

#include <QtCore/QVariant>

#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>

#include <QtGui/QAction>

#include <QtGui/QShortcut>

#include <QtGui/QWindow>

#include <QtGui/QPainter>
#include <QtGui/QPaintEvent>

#include <QtWidgets/QStyle>

#include <QtWidgets/QApplication>
#include <QtWidgets/QToolTip>

#include <QtWidgets/QButtonGroup>

#include <QtWidgets/QComboBox>

#include <QtWidgets/QHBoxLayout>

#include <QtWidgets/QHeaderView>

#include <QtWidgets/QInputDialog>

#include <QtWidgets/QLabel>

#include <QtWidgets/QLineEdit>

#include <QtWidgets/QMainWindow>

#include <QtWidgets/QMenu>

#include <QtWidgets/QMessageBox>

#include <QtWidgets/QProgressDialog>

#include <QtWidgets/QStatusBar>

#include <QtWidgets/QToolBar>

#include <QtWidgets/QToolButton>

#include <QQuickWidget>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QtWidgets/QStackedLayout>
#include <QtWidgets/QVBoxLayout>

#include "Application.h"
#include "icons/IconList.h"
#include "ui/ThemedIconProvider.h"

#include <QtWidgets/QWidget>

#include <QtWidgets/QWidgetAction>

#include "InstancePageProvider.h"

#include "InstanceWindow.h"

#include "JavaCommon.h"

#include "LaunchController.h"

#include <BaseInstance.h>
#include <FileSystem.h>
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"

#include <BuildConfig.h>

#include <DesktopServices.h>

#include <InstanceList.h>

#include <MMCZip.h>

#include <icons/IconList.h>

#include <java/JavaInstallList.h>

#include <java/JavaUtils.h>

#include <launch/LaunchTask.h>

#include <minecraft/auth/AccountList.h>

#include <net/Download.h>

#include <net/NetJob.h>

#include <news/NewsChecker.h>

#include <notifications/NotificationChecker.h>

#include <tools/BaseProfiler.h>

#include <updater/DownloadTask.h>

#include <updater/UpdateChecker.h>

#include "ui/dialogs/AboutDialog.h"
#include "ui/dialogs/FriendsDialog.h"

#include "ui/dialogs/CopyInstanceDialog.h"

#include "ui/dialogs/CreateShortcutDialog.h"

#include "ui/dialogs/CustomMessageBox.h"

#include "ui/dialogs/ExportInstanceDialog.h"
#include "ui/dialogs/GroupInputDialog.h"

#include "ui/dialogs/IconPickerDialog.h"

#include "ui/dialogs/ModrinthExportDialog.h"

#include "ui/dialogs/StatisticsDialog.h"
#include "ui/dialogs/NewInstanceDialog.h"
#include "GlobalResizeFilter.h"

#include "ui/dialogs/NotificationDialog.h"

#include "ui/dialogs/ProgressDialog.h"

#include "ui/dialogs/UpdateDialog.h"

#include "ui/dialogs/VersionSelectDialog.h"

#include "ui/instanceview/InstanceDelegate.h"

#include "ui/instanceview/InstanceProxyModel.h"

#include "ui/instanceview/InstanceView.h"

#include "ui/widgets/LabeledToolButton.h"

#include "ui/widgets/SidePanel.h"

#include "ui/widgets/ToastNotification.h"

#include "ui/widgets/CustomTitleBar.h"

#include "KonamiCode.h"

#include "UpdateController.h"

#include "InstanceCopyTask.h"

#include "InstanceImportTask.h"

#include "MMCTime.h"

namespace {

QString profileInUseFilter(const QString &profileName,

                           const QString &accountName, bool used) {

  QString displayString;

  if (profileName.size() == 0) {

    displayString = QObject::tr("No profile (%1)").arg(accountName);

  } else {

    displayString = profileName;
  }

  if (used) {

    return QObject::tr("%1 (in use)").arg(displayString);

  } else {

    return displayString;
  }
}

} // namespace

// WHY: to hold the pre-translation strings together with the T pointer, so it

// can be retranslated without a lot of ugly code

template <typename T> class Translated {

public:
  Translated() {}

  Translated(QWidget *parent) { m_contained = new T(parent); }

  void setTooltipId(const char *tooltip) { m_tooltip = tooltip; }

  void setTextId(const char *text) { m_text = text; }

  operator T *() { return m_contained; }

  T *operator->() { return m_contained; }

  void retranslate() {

    if (m_text) {

      QString result;

      result = QApplication::translate("MainWindow", m_text);

      if (result.contains("%1")) {

        result = result.arg(BuildConfig.LAUNCHER_NAME);
      }

      m_contained->setText(result);
    }

    if (m_tooltip) {

      QString result;

      result = QApplication::translate("MainWindow", m_tooltip);

      if (result.contains("%1")) {

        result = result.arg(BuildConfig.LAUNCHER_NAME);
      }

      m_contained->setToolTip(result);
    }
  }

private:
  T *m_contained = nullptr;

  const char *m_text = nullptr;

  const char *m_tooltip = nullptr;
};

using TranslatedAction = Translated<QAction>;

using TranslatedToolButton = Translated<QToolButton>;

class TranslatedToolbar {

public:
  TranslatedToolbar() {}

  TranslatedToolbar(QWidget *parent) { m_contained = new QToolBar(parent); }

  void setWindowTitleId(const char *title) { m_title = title; }

  operator QToolBar *() { return m_contained; }

  QToolBar *operator->() { return m_contained; }

  void retranslate() {

    if (m_title) {

      m_contained->setWindowTitle(

          QApplication::translate("MainWindow", m_title));
    }
  }

private:
  QToolBar *m_contained = nullptr;

  const char *m_title = nullptr;
};

class MainWindow::Ui {

public:
  TranslatedAction actionStatistics;
  TranslatedAction actionDonatello;
  TranslatedAction actionMonobank;

  TranslatedAction actionBack;
  TranslatedAction actionAddInstance;

  // TranslatedAction actionRefresh;

  TranslatedAction actionCheckUpdate;

  TranslatedAction actionSettings;

  TranslatedAction actionMoreNews;

  TranslatedAction actionManageAccounts;

  TranslatedAction actionLaunchInstance;

  TranslatedAction actionRenameInstance;

  TranslatedAction actionChangeInstGroup;

  TranslatedAction actionChangeInstIcon;

  TranslatedAction actionEditInstNotes;

  TranslatedAction actionEditInstance;

  TranslatedAction actionWorlds;

  TranslatedAction actionMods;

  TranslatedAction actionViewSelectedInstFolder;

  TranslatedAction actionViewSelectedMCFolder;

  TranslatedAction actionViewSelectedModsFolder;

  TranslatedAction actionDeleteInstance;

  TranslatedAction actionConfig_Folder;

  TranslatedAction actionCopyInstance;

  TranslatedAction actionScreenshots;

  TranslatedAction actionExportInstance;

  TranslatedAction actionCreateShortcut;

  QVector<TranslatedAction *> all_actions;

  LabeledToolButton *renameButton = nullptr;

  LabeledToolButton *changeIconButton = nullptr;

  TranslatedAction actionViewInstanceFolder;



  QMenu *helpMenu = nullptr;

  TranslatedToolButton helpMenuButton;

  TranslatedAction actionDISCORD;

  TranslatedAction actionTELEGRAM;

  TranslatedAction actionAbout;

  QVector<TranslatedToolButton *> all_toolbuttons;

  QWidget *centralWidget = nullptr;

  QHBoxLayout *horizontalLayout = nullptr;

  QStatusBar *statusBar = nullptr;

  TranslatedToolbar mainToolBar;

  TranslatedToolbar newsToolBar;

  QVector<TranslatedToolbar *> all_toolbars;

  bool m_kill = false;

  void updateLaunchAction() {

    if (m_kill) {

      actionLaunchInstance.setTextId(QT_TRANSLATE_NOOP("MainWindow", "Kill"));

      actionLaunchInstance.setTooltipId(

          QT_TRANSLATE_NOOP("MainWindow", "Kill the running instance"));

    } else {

      actionLaunchInstance.setTextId(QT_TRANSLATE_NOOP("MainWindow", "Launch"));

      actionLaunchInstance.setTooltipId(

          QT_TRANSLATE_NOOP("MainWindow", "Launch the selected instance."));
    }

    actionLaunchInstance.retranslate();
  }

  void setLaunchAction(bool kill) {

    m_kill = kill;

    updateLaunchAction();
  }

  void createMainToolbar(QMainWindow *MainWindow) {

    mainToolBar = TranslatedToolbar(MainWindow);

    mainToolBar->setObjectName(QStringLiteral("mainToolBar"));

    mainToolBar->setMovable(false);

    mainToolBar->setAllowedAreas(Qt::LeftToolBarArea);

    mainToolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);

    mainToolBar->setFloatable(false);



    mainToolBar.setWindowTitleId(

        QT_TRANSLATE_NOOP("MainWindow", "Main Toolbar"));

    actionAddInstance = TranslatedAction(MainWindow);

    actionAddInstance->setObjectName(QStringLiteral("actionAddInstance"));

    actionAddInstance->setIcon(APPLICATION->getThemedIcon("new"));

    actionAddInstance.setTextId(

        QT_TRANSLATE_NOOP("MainWindow", "Add Instance"));

    actionAddInstance.setTooltipId(

        QT_TRANSLATE_NOOP("MainWindow", "Add a new instance."));

    all_actions.append(&actionAddInstance);

    actionBack = TranslatedAction(MainWindow);
    actionBack->setObjectName(QStringLiteral("actionBack"));
    actionBack->setIcon(APPLICATION->getThemedIcon("back"));
    actionBack.setTextId(QT_TRANSLATE_NOOP("MainWindow", "Back"));
    actionBack.setTooltipId(QT_TRANSLATE_NOOP("MainWindow", "Back to Instances"));
    all_actions.append(&actionBack);
    mainToolBar->addAction(actionBack);
    actionBack->setVisible(false); // Hidden by default

    QWidget* alignSpacer = new QWidget(MainWindow);
    alignSpacer->setFixedSize(1, 34); // Adjusted to 34 to perfectly align with search bar
    mainToolBar->addWidget(alignSpacer);

    mainToolBar->addAction(actionAddInstance);

    mainToolBar->addSeparator();

    actionViewInstanceFolder = TranslatedAction(MainWindow);
    actionViewInstanceFolder->setObjectName(
        QStringLiteral("actionViewInstanceFolder"));
    actionViewInstanceFolder->setIcon(APPLICATION->getThemedIcon("viewfolder"));
    actionViewInstanceFolder.setTextId(
        QT_TRANSLATE_NOOP("MainWindow", "Folders"));
    actionViewInstanceFolder.setTooltipId(QT_TRANSLATE_NOOP(
        "MainWindow", "Open the instance folder in a file browser."));
    all_actions.append(&actionViewInstanceFolder);

    mainToolBar->addAction(actionViewInstanceFolder);

    actionSettings = TranslatedAction(MainWindow);

    actionSettings->setObjectName(QStringLiteral("actionSettings"));

    actionSettings->setIcon(APPLICATION->getThemedIcon("settings"));

    actionSettings->setMenuRole(QAction::PreferencesRole);

    actionSettings.setTextId(QT_TRANSLATE_NOOP("MainWindow", "Settings"));

    actionSettings.setTooltipId(

        QT_TRANSLATE_NOOP("MainWindow", "Change settings."));

    all_actions.append(&actionSettings);

    mainToolBar->addAction(actionSettings);

    helpMenu = new QMenu(MainWindow);

    helpMenu->setToolTipsVisible(true);

    if (!BuildConfig.BUG_TRACKER_URL.isEmpty()) {

      actionStatistics = TranslatedAction(MainWindow);
      actionStatistics->setObjectName(QStringLiteral("actionStatistics"));
      actionStatistics->setIcon(APPLICATION->getThemedIcon("log"));
      actionStatistics.setTextId("Статистика часу");
      actionStatistics.setTooltipId("Переглянути статистику часу.");
      all_actions.append(&actionStatistics);
      helpMenu->addAction(actionStatistics);

      actionDonatello = TranslatedAction(MainWindow);
      actionDonatello->setObjectName(QStringLiteral("actionDonatello"));
      actionDonatello->setIcon(APPLICATION->getThemedIcon("patreon")); // Use patreon icon or similar
      actionDonatello.setTextId("Donatello");
      actionDonatello.setTooltipId("Підтримати проєкт на Donatello.");
      all_actions.append(&actionDonatello);
      helpMenu->addAction(actionDonatello);

      actionMonobank = TranslatedAction(MainWindow);
      actionMonobank->setObjectName(QStringLiteral("actionMonobank"));
      actionMonobank->setIcon(APPLICATION->getThemedIcon("monobank"));
      actionMonobank.setTextId("Monobank");
      actionMonobank.setTooltipId("Підтримати проєкт на Monobank.");
      all_actions.append(&actionMonobank);
      helpMenu->addAction(actionMonobank);
    }

    if (!BuildConfig.DISCORD_URL.isEmpty()) {

      actionDISCORD = TranslatedAction(MainWindow);
      actionDISCORD->setObjectName(QStringLiteral("actionDISCORD"));
      actionDISCORD->setIcon(APPLICATION->getThemedIcon("discord"));
      actionDISCORD.setTextId("Дискорд");
      actionDISCORD.setTooltipId("Відкрити Дискорд.");
      all_actions.append(&actionDISCORD);
      helpMenu->addAction(actionDISCORD);
    }

    actionTELEGRAM = TranslatedAction(MainWindow);
    actionTELEGRAM->setObjectName(QStringLiteral("actionTELEGRAM"));
    actionTELEGRAM->setIcon(APPLICATION->getThemedIcon("telegram"));
    actionTELEGRAM.setTextId("Telegram");
    actionTELEGRAM.setTooltipId("Відкрити чат в Telegram.");
    all_actions.append(&actionTELEGRAM);

    helpMenu->addAction(actionTELEGRAM);

    actionAbout = TranslatedAction(MainWindow);

    actionAbout->setObjectName(QStringLiteral("actionAbout"));

    actionAbout->setIcon(APPLICATION->getThemedIcon("about"));

    actionAbout->setMenuRole(QAction::AboutRole);

    actionAbout.setTextId(QT_TRANSLATE_NOOP("MainWindow", "About %1"));

    actionAbout.setTooltipId(

        QT_TRANSLATE_NOOP("MainWindow", "View information about %1."));

    all_actions.append(&actionAbout);

    helpMenu->addAction(actionAbout);

    helpMenuButton = TranslatedToolButton(MainWindow);

    helpMenuButton.setTextId(QT_TRANSLATE_NOOP("MainWindow", "Help"));

    helpMenuButton.setTooltipId(

        QT_TRANSLATE_NOOP("MainWindow", "Get help with %1 or Minecraft."));

    helpMenuButton->setMenu(helpMenu);

    helpMenuButton->setPopupMode(QToolButton::InstantPopup);

    helpMenuButton->setToolButtonStyle(Qt::ToolButtonIconOnly);

    helpMenuButton->setIcon(APPLICATION->getThemedIcon("help"));

    helpMenuButton->setFocusPolicy(Qt::NoFocus);

    all_toolbuttons.append(&helpMenuButton);

    QWidgetAction *helpButtonAction = new QWidgetAction(MainWindow);

    helpButtonAction->setDefaultWidget(helpMenuButton);

    mainToolBar->addAction(helpButtonAction);

    if (BuildConfig.UPDATER_ENABLED) {

      actionCheckUpdate = TranslatedAction(MainWindow);

      actionCheckUpdate->setObjectName(QStringLiteral("actionCheckUpdate"));

      actionCheckUpdate->setIcon(APPLICATION->getThemedIcon("checkupdate"));

      actionCheckUpdate.setTextId(QT_TRANSLATE_NOOP("MainWindow", "Update"));

      actionCheckUpdate.setTooltipId(

          QT_TRANSLATE_NOOP("MainWindow", "Check for new updates for %1."));

      all_actions.append(&actionCheckUpdate);

      mainToolBar->addAction(actionCheckUpdate);
    }

    mainToolBar->addSeparator();

    // profile menu and its actions

    actionManageAccounts = TranslatedAction(MainWindow);

    actionManageAccounts->setObjectName(QStringLiteral("actionManageAccounts"));

    actionManageAccounts.setTextId(

        QT_TRANSLATE_NOOP("MainWindow", "Manage Accounts"));

    // FIXME: no tooltip!

    actionManageAccounts->setCheckable(false);

    actionManageAccounts->setIcon(APPLICATION->getThemedIcon("accounts"));

    all_actions.append(&actionManageAccounts);

    all_toolbars.append(&mainToolBar);

    MainWindow->addToolBar(Qt::LeftToolBarArea, mainToolBar);
  }

  void createStatusBar(QMainWindow *MainWindow) {

    statusBar = new QStatusBar(MainWindow);

    statusBar->setObjectName(QStringLiteral("statusBar"));
    statusBar->setFixedHeight(22);
    statusBar->setStyleSheet(
        "QStatusBar { border-top: 1px solid rgba(255,255,255,0.06); background: transparent; }"
        "QStatusBar QLabel { font-size: 11px; color: rgba(255,255,255,0.45); padding: 0 8px; }");

    MainWindow->setStatusBar(statusBar);
  }

  void createInstanceActions(QMainWindow *MainWindow) {
    actionChangeInstIcon = TranslatedAction(MainWindow);
    actionChangeInstIcon->setObjectName(QStringLiteral("actionChangeInstIcon"));
    actionChangeInstIcon->setIcon(APPLICATION->getThemedIcon("logo"));
    actionChangeInstIcon->setIconVisibleInMenu(true);
    actionChangeInstIcon.setTextId(
        QT_TRANSLATE_NOOP("MainWindow", "Change Icon"));
    actionChangeInstIcon.setTooltipId(QT_TRANSLATE_NOOP(
        "MainWindow", "Change the selected instance's icon."));
    all_actions.append(&actionChangeInstIcon);

    actionRenameInstance = TranslatedAction(MainWindow);
    actionRenameInstance->setObjectName(QStringLiteral("actionRenameInstance"));
    actionRenameInstance.setTextId(QT_TRANSLATE_NOOP("MainWindow", "Rename"));
    actionRenameInstance.setTooltipId(
        QT_TRANSLATE_NOOP("MainWindow", "Rename the selected instance."));
    all_actions.append(&actionRenameInstance);

    actionChangeInstGroup = TranslatedAction(MainWindow);
    actionChangeInstGroup->setObjectName(
        QStringLiteral("actionChangeInstGroup"));
    actionChangeInstGroup.setTextId(
        QT_TRANSLATE_NOOP("MainWindow", "Change Group"));
    actionChangeInstGroup.setTooltipId(QT_TRANSLATE_NOOP(
        "MainWindow", "Change the selected instance's group."));
    all_actions.append(&actionChangeInstGroup);

    actionLaunchInstance = TranslatedAction(MainWindow);
    actionLaunchInstance->setObjectName(QStringLiteral("actionLaunchInstance"));
    all_actions.append(&actionLaunchInstance);

    actionEditInstance = TranslatedAction(MainWindow);
    actionEditInstance->setObjectName(QStringLiteral("actionEditInstance"));
    actionEditInstance.setTextId(
        QT_TRANSLATE_NOOP("MainWindow", "Edit Instance"));
    actionEditInstance.setTooltipId(QT_TRANSLATE_NOOP(
        "MainWindow", "Change the instance settings, mods and versions."));
    all_actions.append(&actionEditInstance);

    actionEditInstNotes = TranslatedAction(MainWindow);
    actionEditInstNotes->setObjectName(QStringLiteral("actionEditInstNotes"));
    actionEditInstNotes.setTextId(
        QT_TRANSLATE_NOOP("MainWindow", "Edit Notes"));
    actionEditInstNotes.setTooltipId(QT_TRANSLATE_NOOP(
        "MainWindow", "Edit the notes for the selected instance."));
    all_actions.append(&actionEditInstNotes);

    actionMods = TranslatedAction(MainWindow);
    actionMods->setObjectName(QStringLiteral("actionMods"));
    actionMods.setTextId(QT_TRANSLATE_NOOP("MainWindow", "View Mods"));
    actionMods.setTooltipId(
        QT_TRANSLATE_NOOP("MainWindow", "View the mods of this instance."));
    all_actions.append(&actionMods);

    actionWorlds = TranslatedAction(MainWindow);
    actionWorlds->setObjectName(QStringLiteral("actionWorlds"));
    actionWorlds.setTextId(QT_TRANSLATE_NOOP("MainWindow", "View Worlds"));
    actionWorlds.setTooltipId(
        QT_TRANSLATE_NOOP("MainWindow", "View the worlds of this instance."));
    all_actions.append(&actionWorlds);

    actionScreenshots = TranslatedAction(MainWindow);
    actionScreenshots->setObjectName(QStringLiteral("actionScreenshots"));
    actionScreenshots.setTextId(
        QT_TRANSLATE_NOOP("MainWindow", "Manage Screenshots"));
    actionScreenshots.setTooltipId(QT_TRANSLATE_NOOP(
        "MainWindow", "View and upload screenshots for this instance."));
    all_actions.append(&actionScreenshots);

    actionViewSelectedMCFolder = TranslatedAction(MainWindow);
    actionViewSelectedMCFolder->setObjectName(
        QStringLiteral("actionViewSelectedMCFolder"));
    actionViewSelectedMCFolder.setTextId(
        QT_TRANSLATE_NOOP("MainWindow", "Minecraft Folder"));
    actionViewSelectedMCFolder.setTooltipId(QT_TRANSLATE_NOOP(
        "MainWindow",
        "Open the selected instance's minecraft folder in a file browser."));
    all_actions.append(&actionViewSelectedMCFolder);

    actionConfig_Folder = TranslatedAction(MainWindow);
    actionConfig_Folder->setObjectName(QStringLiteral("actionConfig_Folder"));
    actionConfig_Folder.setTextId(
        QT_TRANSLATE_NOOP("MainWindow", "Config Folder"));
    actionConfig_Folder.setTooltipId(
        QT_TRANSLATE_NOOP("MainWindow", "Open the instance's config folder."));
    all_actions.append(&actionConfig_Folder);

    actionViewSelectedInstFolder = TranslatedAction(MainWindow);
    actionViewSelectedInstFolder->setObjectName(
        QStringLiteral("actionViewSelectedInstFolder"));
    actionViewSelectedInstFolder.setTextId(
        QT_TRANSLATE_NOOP("MainWindow", "Instance Folder"));
    actionViewSelectedInstFolder.setTooltipId(QT_TRANSLATE_NOOP(
        "MainWindow",
        "Open the selected instance's root folder in a file browser."));
    all_actions.append(&actionViewSelectedInstFolder);

    actionCreateShortcut = TranslatedAction(MainWindow);
    actionCreateShortcut->setObjectName(QStringLiteral("actionCreateShortcut"));
    actionCreateShortcut.setTextId(
        QT_TRANSLATE_NOOP("MainWindow", "Create Shortcut"));
    actionCreateShortcut.setTooltipId(QT_TRANSLATE_NOOP(
        "MainWindow", "Create a shortcut that launches the selected instance"));
    all_actions.append(&actionCreateShortcut);

    actionExportInstance = TranslatedAction(MainWindow);
    actionExportInstance->setObjectName(QStringLiteral("actionExportInstance"));
    actionExportInstance.setTextId(
        QT_TRANSLATE_NOOP("MainWindow", "Export Instance"));
    actionExportInstance.setTooltipId(QT_TRANSLATE_NOOP(
        "MainWindow", "Export the selected instance as a zip file."));
    all_actions.append(&actionExportInstance);

    actionDeleteInstance = TranslatedAction(MainWindow);
    actionDeleteInstance->setObjectName(QStringLiteral("actionDeleteInstance"));
    actionDeleteInstance.setTextId(QT_TRANSLATE_NOOP("MainWindow", "Delete"));
    actionDeleteInstance.setTooltipId(
        QT_TRANSLATE_NOOP("MainWindow", "Delete the selected instance."));
    all_actions.append(&actionDeleteInstance);

    actionCopyInstance = TranslatedAction(MainWindow);
    actionCopyInstance->setObjectName(QStringLiteral("actionCopyInstance"));
    actionCopyInstance->setIcon(APPLICATION->getThemedIcon("copy"));
    actionCopyInstance.setTextId(
        QT_TRANSLATE_NOOP("MainWindow", "Copy Instance"));
    actionCopyInstance.setTooltipId(
        QT_TRANSLATE_NOOP("MainWindow", "Copy the selected instance."));
    all_actions.append(&actionCopyInstance);
  }

  void setupUi(QMainWindow *MainWindow) {

    if (MainWindow->objectName().isEmpty()) {

      MainWindow->setObjectName(QStringLiteral("MainWindow"));
    }

    MainWindow->resize(1080, 680);

    MainWindow->setWindowIcon(APPLICATION->getThemedIcon("logo"));

    MainWindow->setWindowTitle(BuildConfig.LAUNCHER_DISPLAYNAME);

#ifndef QT_NO_ACCESSIBILITY

    MainWindow->setAccessibleName(BuildConfig.LAUNCHER_NAME);

#endif

    qDebug() << "setupUi: createMainToolbar";
    createMainToolbar(MainWindow);

    centralWidget = new QWidget(MainWindow);

    centralWidget->setObjectName(QStringLiteral("centralWidget"));

    horizontalLayout = new QHBoxLayout(centralWidget);

    horizontalLayout->setSpacing(0);

    horizontalLayout->setObjectName(QStringLiteral("horizontalLayout"));

    horizontalLayout->setSizeConstraint(QLayout::SetDefaultConstraint);

    horizontalLayout->setContentsMargins(0, 0, 0, 0);

    MainWindow->setCentralWidget(centralWidget);

    qDebug() << "setupUi: createStatusBar";
    createStatusBar(MainWindow);

    qDebug() << "setupUi: createInstanceActions";
    createInstanceActions(MainWindow);

    qDebug() << "setupUi: retranslateUi";
    retranslateUi(MainWindow);

    qDebug() << "setupUi: connectSlotsByName";
    QMetaObject::connectSlotsByName(MainWindow);

    MainWindow->setCorner(Qt::BottomLeftCorner, Qt::LeftDockWidgetArea);

    qDebug() << "setupUi: DONE";
  } // setupUi

  void retranslateUi(QMainWindow *MainWindow) {

    QString winTitle = tr("%1 - Version %2", "Launcher - Version X")

                           .arg(BuildConfig.LAUNCHER_DISPLAYNAME,

                                BuildConfig.printableVersionString());

    if (!BuildConfig.BUILD_PLATFORM.isEmpty()) {

      winTitle += tr(" on %1", "on platform, as in operating system")

                      .arg(BuildConfig.BUILD_PLATFORM);
    }

    MainWindow->setWindowTitle(winTitle);

    // all the actions

    for (auto *item : all_actions) {

      item->retranslate();
    }

    for (auto *item : all_toolbars) {

      item->retranslate();
    }

    for (auto *item : all_toolbuttons) {

      item->retranslate();
    }

    // submenu buttons

    helpMenuButton->setText(tr("Help"));

  } // retranslateUi
};

MainWindow::MainWindow(QWidget *parent)

    : QMainWindow(parent), ui(new MainWindow::Ui) {
#ifdef Q_OS_WIN
  // On Windows, we don't use FramelessWindowHint because it breaks Aero Snap,
  // Taskbar integration, and standard maximize behavior.
  // Instead, we use a standard window and remove the frame in NCCALCSIZE.
#else
  setWindowFlags(Qt::FramelessWindowHint | windowFlags());
#endif

#ifdef Q_OS_WIN
  HWND hwnd = (HWND)winId();
  LONG style = GetWindowLong(hwnd, GWL_STYLE);
  // WS_THICKFRAME and WS_CAPTION are required for native Aero Snap / Shadow
  SetWindowLong(hwnd, GWL_STYLE,
                style | WS_THICKFRAME | WS_CAPTION | WS_MAXIMIZEBOX |
                    WS_MINIMIZEBOX);
                    
  // CRITICAL: DWM Bug Fix for Windows 10/11
  // Extend frame into client area to enable DWM shadow rendering.
  // Using {0,0,0,1} instead of {1,1,1,1} to avoid the visible accent-colored
  // border that Windows 11 renders for DWM-extended frames.
  MARGINS margins = {0, 0, 0, 1};
  DwmExtendFrameIntoClientArea(hwnd, &margins);
#endif

  ui->setupUi(this);
  ui->horizontalLayout->setSizeConstraint(QLayout::SetNoConstraint);

  // Install global resize filter to handle frameless window resizing in pure Qt
  auto resizeFilter = new GlobalResizeFilter(this);
  qApp->installEventFilter(resizeFilter);

  // OSX magic.

  setUnifiedTitleAndToolBarOnMac(true);

  // Global shortcuts

  {

    // FIXME: This is kinda weird. and bad. We need some kind of managed

    // shutdown.

    auto q = new QShortcut(QKeySequence::Quit, this);

    connect(q, SIGNAL(activated()), qApp, SLOT(quit()));
  }

  // Konami Code

  {

    secretEventFilter = new KonamiCode(this);

    connect(secretEventFilter, &KonamiCode::triggered, this,

            &MainWindow::konamiTriggered);
  }

  // Create the instance list widget

  {

    m_pageStack = new QStackedWidget(ui->centralWidget);
    m_pageStack->setMinimumSize(0, 0);
    ui->horizontalLayout->addWidget(m_pageStack);

    auto *sidebarWidget = GuiUtil::createQuickWidget(ui->centralWidget);
    sidebarWidget->setObjectName(QStringLiteral("qmlSidebarWidget"));
    sidebarWidget->setFixedWidth(48);
    sidebarWidget->rootContext()->setContextProperty("launcherController", this);
    auto *sidebarContainer = new QWidget(ui->centralWidget);
    sidebarContainer->setFixedWidth(48);
    auto *sidebarLayout = new QStackedLayout(sidebarContainer);
    sidebarLayout->setContentsMargins(0, 0, 0, 0);
    sidebarLayout->addWidget(sidebarWidget);
    auto *sidebarErrorLabel = new QLabel(sidebarContainer);
    sidebarErrorLabel->setAlignment(Qt::AlignCenter);
    sidebarErrorLabel->setToolTip(tr("The navigation panel could not be loaded."));
    sidebarLayout->addWidget(sidebarErrorLabel);
    sidebarLayout->setCurrentWidget(sidebarWidget);

    const auto showSidebarLoadError = [sidebarWidget, sidebarLayout,
                                       sidebarErrorLabel]() {
      QStringList details;
      for (const auto &error : sidebarWidget->errors()) {
        details.append(error.toString());
      }
      if (details.isEmpty()) {
        details.append(QObject::tr("No QML diagnostic was provided."));
      }
      qCritical() << "Sidebar QML failed to load:" << details.join('\n');
      sidebarErrorLabel->setText(QStringLiteral("!"));
      sidebarErrorLabel->setToolTip(details.join('\n'));
      sidebarLayout->setCurrentWidget(sidebarErrorLabel);
    };
    connect(sidebarWidget, &QQuickWidget::statusChanged, this,
            [sidebarWidget, showSidebarLoadError](QQuickWidget::Status status) {
              if (status == QQuickWidget::Error ||
                  (status == QQuickWidget::Ready &&
                   !sidebarWidget->rootObject())) {
                showSidebarLoadError();
              }
            });
    sidebarWidget->setSource(QUrl(QStringLiteral("qrc:/qml/Sidebar.qml")));
    if (sidebarWidget->status() == QQuickWidget::Error ||
        (sidebarWidget->status() == QQuickWidget::Ready &&
         !sidebarWidget->rootObject())) {
      showSidebarLoadError();
    }
    ui->horizontalLayout->insertWidget(0, sidebarContainer);

    m_instanceViewPage = new QWidget(m_pageStack);
    auto *verticalLayout = new QVBoxLayout(m_instanceViewPage);

    verticalLayout->setContentsMargins(0, 0, 0, 0);

    verticalLayout->setSpacing(0);

  m_titleBar = new CustomTitleBar(this);
  this->setMenuWidget(m_titleBar);
  this->setContentsMargins(0, 0, 0, 0);
#ifdef Q_OS_WIN
  if (HWND hwnd = reinterpret_cast<HWND>(winId())) {
    COLORREF borderColor = 0x00463b33; // #333b46 subtle gray window edge
    DwmSetWindowAttribute(hwnd, 34, &borderColor, sizeof(borderColor));
  }
#endif

    auto *searchLayout = new QHBoxLayout();

    searchLayout->setContentsMargins(0, 0, 0, 0);

    searchLayout->setSpacing(0);

    m_searchBar = new QLineEdit(ui->centralWidget);

    m_searchBar->setPlaceholderText(tr("Search instances..."));

    m_searchBar->setClearButtonEnabled(true);

    searchLayout->addWidget(m_searchBar);

    connect(m_searchBar, &QLineEdit::textChanged, this,

            &MainWindow::searchTextChanged);

    m_sortBox = new QComboBox(ui->centralWidget);

    m_sortBox->addItem(tr("Sort by Name"), 0);

    m_sortBox->addItem(tr("Sort by Last Played"), 1);

    m_sortBox->addItem(tr("Sort by Version"), 2);

    QString sortMode = APPLICATION->settings()->get("InstSortMode").toString();

    if (sortMode == "LastLaunch")

      m_sortBox->setCurrentIndex(1);

    else if (sortMode == "Version")

      m_sortBox->setCurrentIndex(2);

    else

      m_sortBox->setCurrentIndex(0);

    searchLayout->addWidget(m_sortBox);

    connect(m_sortBox, QOverload<int>::of(&QComboBox::currentIndexChanged),

            this, &MainWindow::sortModeChanged);

    verticalLayout->addLayout(searchLayout);

    view = new InstanceView(ui->centralWidget);

    view->setSelectionMode(QAbstractItemView::SingleSelection);

    // FIXME: leaks ListViewDelegate

    ListViewDelegate *delegate = new ListViewDelegate(this);

    view->setItemDelegate(delegate);

    connect(delegate, &ListViewDelegate::launchRequested, this, [this](QModelIndex index) {
      view->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
      instanceActivated(index);
    });

    connect(delegate, &ListViewDelegate::configRequested, this, [this](QModelIndex index) {
      view->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
      on_actionEditInstance_triggered();
    });

    view->setFrameShape(QFrame::NoFrame);

    // do not show ugly blue border on the mac

    view->setAttribute(Qt::WA_MacShowFocusRect, false);

    view->installEventFilter(this);

    connect(view, &InstanceView::droppedURLs, this, &MainWindow::droppedURLs,

            Qt::QueuedConnection);

    connect(view, &InstanceView::droppedURLsOnIndex, this,

            &MainWindow::droppedURLsOnIndex, Qt::QueuedConnection);

    proxymodel = new InstanceProxyModel(this);

    proxymodel->setSourceModel(APPLICATION->instances().get());

    proxymodel->sort(0);

    connect(proxymodel, &InstanceProxyModel::dataChanged, this,

            &MainWindow::instanceDataChanged);

    view->setModel(proxymodel);

    view->setSourceOfGroupCollapseStatus([](const QString &groupName) -> bool {
      return APPLICATION->instances()->isGroupCollapsed(groupName);
    });

    connect(view, &InstanceView::groupStateChanged,

            APPLICATION->instances().get(),

            &InstanceList::on_GroupStateChanged);

    // HIDE THE OLD C++ UI ELEMENTS
    m_searchBar->hide();
    m_sortBox->hide();
    view->hide();
    ui->mainToolBar->hide();
    ui->statusBar->hide();

    // ADD THE QML UI INSTEAD
    auto *qmlWidget = GuiUtil::createQuickWidget(m_instanceViewPage);
    qmlWidget->setObjectName(QStringLiteral("mainQmlWidget"));
    qmlWidget->rootContext()->setContextProperty("launcherController", this);
    qmlWidget->rootContext()->setContextProperty("instanceModel", static_cast<QObject*>(proxymodel));

    auto *qmlContainer = new QWidget(m_instanceViewPage);
    auto *qmlStack = new QStackedLayout(qmlContainer);
    qmlStack->setContentsMargins(0, 0, 0, 0);
    qmlStack->addWidget(qmlWidget);
    auto *qmlErrorLabel = new QLabel(qmlContainer);
    qmlErrorLabel->setAlignment(Qt::AlignCenter);
    qmlErrorLabel->setWordWrap(true);
    qmlErrorLabel->setStyleSheet(
        "QLabel { background: #1a1a1b; color: #ffffff; padding: 24px; }");
    qmlStack->addWidget(qmlErrorLabel);
    qmlStack->setCurrentWidget(qmlWidget);

    const auto showQmlLoadError = [qmlWidget, qmlStack, qmlErrorLabel]() {
      QStringList details;
      for (const auto &error : qmlWidget->errors()) {
        details.append(error.toString());
      }
      if (details.isEmpty()) {
        details.append(QObject::tr("No QML diagnostic was provided."));
      }
      qCritical() << "Main QML failed to load:" << details.join('\n');
      qmlErrorLabel->setText(
          QObject::tr("The launcher interface could not be loaded:\n\n%1")
              .arg(details.join('\n')));
      qmlStack->setCurrentWidget(qmlErrorLabel);
    };
    connect(qmlWidget, &QQuickWidget::statusChanged, this,
            [qmlWidget, showQmlLoadError](QQuickWidget::Status status) {
              if (status == QQuickWidget::Error) {
                showQmlLoadError();
              } else if (status == QQuickWidget::Ready &&
                         !qmlWidget->rootObject()) {
                showQmlLoadError();
              }
            });
    qmlWidget->setSource(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (qmlWidget->status() == QQuickWidget::Error ||
        (qmlWidget->status() == QQuickWidget::Ready &&
         !qmlWidget->rootObject())) {
      showQmlLoadError();
    }
    
    // Pass focus and add to layout
    qmlWidget->setFocusPolicy(Qt::StrongFocus);
    verticalLayout->addWidget(qmlContainer);

    m_pageStack->addWidget(m_instanceViewPage);

    const auto updateNavigationControls = [this](int currentIndex) {
      ui->actionBack->setVisible(false);
      ui->mainToolBar->hide();
      const bool showPageStatus =
          m_pageStack->widget(currentIndex) != m_instanceViewPage;
      ui->statusBar->setVisible(showPageStatus);
      emit navigationChanged();
    };
    connect(m_pageStack, &QStackedWidget::currentChanged, this,
            updateNavigationControls);
    updateNavigationControls(m_pageStack->currentIndex());
  }

  // Back button connection
  connect(ui->actionBack.operator->(), &QAction::triggered, this, &MainWindow::showInstanceView);

  // start instance when double-clicked

  connect(view, &InstanceView::activated, this, &MainWindow::instanceActivated);

  // quick actions

  connect(view, &InstanceView::requestLaunch, this, [this](QModelIndex index) {
    view->selectionModel()->setCurrentIndex(

        index, QItemSelectionModel::ClearAndSelect);

    instanceActivated(index);
  });

  connect(view, &InstanceView::requestConfig, this, [this](QModelIndex index) {
    view->selectionModel()->setCurrentIndex(

        index, QItemSelectionModel::ClearAndSelect);

    on_actionEditInstance_triggered();
  });

  // track the selection -- update the instance toolbar

  connect(view->selectionModel(), &QItemSelectionModel::currentChanged, this,

          &MainWindow::instanceChanged);

  // track icon changes and update the toolbar!

  connect(APPLICATION->icons().get(), &IconList::iconUpdated, this,

          &MainWindow::iconUpdated);

  // model reset -> selection is invalid. All the instance pointers are wrong.

  connect(APPLICATION->instances().get(), &InstanceList::dataIsInvalid, this,

          &MainWindow::selectionBad);

  // handle newly added instances

  connect(APPLICATION->instances().get(), &InstanceList::instanceSelectRequest,

          this, &MainWindow::instanceSelectRequest);

  // When the global settings page closes, we want to know about it and update

  // our state

  connect(APPLICATION, &Application::globalSettingsClosed, this,

          &MainWindow::globalSettingsClosed);

  connect(APPLICATION->accounts().get(), &AccountList::defaultAccountChanged,

          this, &MainWindow::defaultAccountChanged);

  connect(APPLICATION->accounts().get(), &AccountList::accountChanged, this,

          &MainWindow::defaultAccountChanged);

  // Show initial account

  defaultAccountChanged();

  if (BuildConfig.UPDATER_ENABLED) {

    bool updatesAllowed = APPLICATION->updatesAreAllowed();

    updatesAllowedChanged(updatesAllowed);

    // NOTE: calling the operator like that is an ugly hack to appease ancient

    // gcc...

    connect(ui->actionCheckUpdate.operator->(), &QAction::triggered, this,

            &MainWindow::checkForUpdates);

    // set up the updater object.

    auto updater = APPLICATION->updateChecker();

    connect(updater.get(), &UpdateChecker::updateAvailable, this,

            &MainWindow::updateAvailable);

    connect(updater.get(), &UpdateChecker::noUpdateFound, this,

            &MainWindow::updateNotAvailable);

    connect(updater.get(), &UpdateChecker::updateCheckError, this,
            [this](QString reason) {
              CustomMessageBox::selectable(
                  this, tr("Update Check Failed"),
                  tr("Failed to check for updates:\n%1").arg(reason),
                  QMessageBox::Warning)
                  ->show();
            });

    // if automatic update checks are allowed, start one shortly after UI shows.

    if (APPLICATION->settings()->get("AutoUpdate").toBool() && updatesAllowed) {

      QTimer::singleShot(1500, this, [updater]() {
        updater->checkForUpdate(false);
      });
    }
  }

  {

    auto checker = new NotificationChecker();

    checker->setNotificationsUrl(QUrl(BuildConfig.NOTIFICATION_URL));

    checker->setApplicationPlatform(BuildConfig.BUILD_PLATFORM);

    checker->setApplicationFullVersion(BuildConfig.FULL_VERSION_STR);

    m_notificationChecker.reset(checker);

    connect(m_notificationChecker.get(),

            &NotificationChecker::notificationCheckFinished, this,

            &MainWindow::notificationsChanged);

    checker->checkForNotifications();
  }

  setSelectedInstanceById(

      APPLICATION->settings()->get("SelectedInstance").toString());

  // Hide the instance toolbar by default until an instance is selected


  // removing this looks stupid

  view->setFocus();

  // Setup system tray icon

  if (QSystemTrayIcon::isSystemTrayAvailable()) {

    m_trayIcon = new QSystemTrayIcon(APPLICATION->getThemedIcon("logo"), this);

    QMenu *trayMenu = new QMenu(this);

    QAction *showHideAction = trayMenu->addAction(tr("Show/Hide MainWindow"));

    connect(showHideAction, &QAction::triggered, this, [this]() {
      if (isVisible()) {

        hide();

      } else {

        showNormal();

        activateWindow();
      }
    });

    trayMenu->addAction(ui->actionSettings);

    trayMenu->addSeparator();

    QAction *quitAction = trayMenu->addAction(tr("Quit"));

    connect(quitAction, &QAction::triggered, qApp, &QApplication::quit);

    m_trayIcon->setContextMenu(trayMenu);

    m_trayIcon->show();

    connect(m_trayIcon, &QSystemTrayIcon::activated, this,

            &MainWindow::handleTrayIconActivation);
  }

  retranslateUi();
}

void MainWindow::retranslateUi() {
  if (m_selectedInstance) {

  } else {
  }

  for (const auto &objectName :
       {QStringLiteral("mainQmlWidget"), QStringLiteral("qmlSidebarWidget")}) {
    if (auto qmlWidget = this->findChild<QQuickWidget *>(objectName)) {
      qmlWidget->engine()->retranslate();
    }
  }

  ui->retranslateUi(this);
  if (!m_pageStack || m_pageStack->currentWidget() == m_instanceViewPage) {
    updateTitleBarText();
  }
}

MainWindow::~MainWindow() {
  if (m_trayIcon) {
    m_trayIcon->hide();
  }
}

QMenu *MainWindow::createPopupMenu() {

  QMenu *filteredMenu = QMainWindow::createPopupMenu();

  filteredMenu->removeAction(ui->mainToolBar->toggleViewAction());

  return filteredMenu;
}

void MainWindow::konamiTriggered() {

  qDebug() << "Super Secret Mode ACTIVATED!";
}

void MainWindow::showInstanceView() {
  const QSize windowSize = size();
  QWidget *current = m_pageStack->currentWidget();
  if (current != m_instanceViewPage) {
    if (current) {
      bool isAlreadyClosing = current->property("isClosing").toBool();
      if (!isAlreadyClosing) {
        current->setProperty("isClosing", true);
        if (!current->close()) {
          current->setProperty("isClosing", false);
          return;
        }
      }
      m_pageStack->removeWidget(current);
      if (!current->testAttribute(Qt::WA_DeleteOnClose)) {
        current->deleteLater();
      }
    }
    m_pageStack->setCurrentWidget(m_instanceViewPage);
  }
  resize(windowSize);

  ui->actionBack->setVisible(false);
  ui->mainToolBar->hide();
  ui->statusBar->hide();
  emit navigationChanged();

  updateTitleBarText();
}

void MainWindow::updateTitleBarText() {
  if (m_titleBar) {
    m_titleBar->setTitle(BuildConfig.LAUNCHER_DISPLAYNAME);
  }
}

void MainWindow::showPage(QWidget *page) {
  const QSize windowSize = size();
  if (m_pageStack->indexOf(page) == -1) {
    m_pageStack->addWidget(page);
  }
  m_pageStack->setCurrentWidget(page);
  resize(windowSize);
  ui->actionBack->setVisible(false);
  ui->mainToolBar->hide();
  ui->statusBar->show();
  emit navigationChanged();

  if (page->windowTitle().isEmpty()) {
     m_titleBar->setTitle(BuildConfig.LAUNCHER_DISPLAYNAME);
  } else {
     m_titleBar->setTitle(QString("%1 / %2").arg(BuildConfig.LAUNCHER_DISPLAYNAME, page->windowTitle()));
  }

}

bool MainWindow::canGoBack() const {
  return m_pageStack && m_pageStack->currentWidget() != m_instanceViewPage;
}

QString MainWindow::getWallpaper() const {
  QString bgPath =
      APPLICATION->settings()->get("CustomBackgroundImage").toString();
  if (bgPath.isEmpty()) {
    bgPath = APPLICATION->settings()->get("BackgroundWallpaper").toString();
  }
  if (bgPath.isEmpty()) {
    return QString();
  }
  if (bgPath.startsWith("qrc:") || bgPath.startsWith("file:")) {
    return bgPath;
  }
  return QUrl::fromLocalFile(bgPath).toString();
}

QVariantList MainWindow::getInstanceGroups() const {
  QVariantList result;
  if (!proxymodel || !APPLICATION->instances()) {
    return result;
  }

  auto instances = APPLICATION->instances();
  QStringList groups = instances->getGroups();
  groups.removeAll(QString());
  groups.removeDuplicates();
  groups.sort(Qt::CaseInsensitive);
  groups.prepend(QString());

  QMap<QString, QVariantList> instancesByGroup;
  for (const auto &group : groups) {
    instancesByGroup.insert(group, {});
  }

  for (int row = 0; row < proxymodel->rowCount(); ++row) {
    const auto index = proxymodel->index(row, 0);
    const QString group = index.data(InstanceList::GroupRole).toString();
    if (!instancesByGroup.contains(group)) {
      instancesByGroup.insert(group, {});
      groups.append(group);
    }

    QVariantMap instance;
    instance.insert("instanceId",
                    index.data(InstanceList::InstanceIDRole).toString());
    instance.insert("display", index.data(Qt::DisplayRole).toString());
    instance.insert("iconKey",
                    index.data(InstanceList::InstanceIconKeyRole).toString());
    instance.insert("modelIndex", row);

    BaseInstance *baseInst = static_cast<BaseInstance *>(index.data(InstanceList::InstancePointerRole).value<void *>());
    if (baseInst) {
      instance.insert("isRunning", baseInst->isRunning());

      int64_t totalSec = baseInst->totalTimePlayed();
      if (totalSec > 0) {
        int hours = totalSec / 3600;
        int minutes = (totalSec % 3600) / 60;
        if (hours > 0) {
          instance.insert("playTime", QString("%1h %2m").arg(hours).arg(minutes));
        } else {
          instance.insert("playTime", QString("%1m").arg(minutes));
        }
      }

      auto mcInst = dynamic_cast<MinecraftInstance *>(baseInst);
      if (mcInst) {
        auto profile = mcInst->getPackProfile();
        if (profile) {
          QString mcVer = profile->getComponentVersion("net.minecraft");
          instance.insert("gameVersion", mcVer);

          QString loader;
          if (!profile->getComponentVersion("net.fabricmc.fabric-loader").isEmpty()) {
            loader = "Fabric";
          } else if (!profile->getComponentVersion("net.neoforged").isEmpty()) {
            loader = "NeoForge";
          } else if (!profile->getComponentVersion("net.minecraftforge").isEmpty()) {
            loader = "Forge";
          } else if (!profile->getComponentVersion("org.quiltmc.quilt-loader").isEmpty()) {
            loader = "Quilt";
          }
          instance.insert("loader", loader);
        }
      }

      QDir ssDir(FS::PathCombine(baseInst->gameRoot(), "screenshots"));
      if (!ssDir.exists()) {
        ssDir.setPath(FS::PathCombine(baseInst->instanceRoot(), "screenshots"));
      }
      if (ssDir.exists()) {
        auto list = ssDir.entryInfoList(QStringList() << "*.png" << "*.jpg", QDir::Files, QDir::Time);
        if (!list.isEmpty()) {
          instance.insert("screenshot", QUrl::fromLocalFile(list.first().absoluteFilePath()).toString());
        }
      }
    }

    instancesByGroup[group].append(instance);
  }

  for (const auto &group : groups) {
    const auto groupInstances = instancesByGroup.value(group);
    if (group.isEmpty() && groupInstances.isEmpty()) {
      continue;
    }

    QVariantMap section;
    section.insert("name", group);
    section.insert("label", group.isEmpty() ? tr("Ungrouped") : group);
    section.insert("instances", groupInstances);
    section.insert("collapsed",
                   !group.isEmpty() && instances->isGroupCollapsed(group));
    result.append(section);
  }

  return result;
}

void MainWindow::setGroupCollapsed(const QString &group, bool collapsed) {
  if (!group.isEmpty() && APPLICATION->instances()) {
    APPLICATION->instances()->on_GroupStateChanged(group, collapsed);
  }
}

int MainWindow::getSortModeIndex() const {
  const QString sortMode =
      APPLICATION->settings()->get("InstSortMode").toString();
  if (sortMode == "LastLaunch") {
    return 1;
  }
  if (sortMode == "Version") {
    return 2;
  }
  return 0;
}

QString MainWindow::getAccentColor() const {
  QString accentStr = APPLICATION->settings()->get("CustomAccentColor").toString();
  if (accentStr.isEmpty()) {
      return "#ffae00";
  }
  return accentStr;
}

QString MainWindow::getThemedIconUrl(const QString &name) const {
    return "image://themedicon/" + name;
}

void MainWindow::on_actionViewCentralModsFolder_triggered() {
  DesktopServices::openDirectory(
      APPLICATION->settings()->get("CentralModsDir").toString());
}

bool MainWindow::hasStatisticsAction() const {
  return !BuildConfig.BUG_TRACKER_URL.isEmpty();
}

bool MainWindow::hasDiscordAction() const {
  return !BuildConfig.DISCORD_URL.isEmpty();
}

QString MainWindow::getAboutMenuLabel() const {
  return tr("About %1").arg(BuildConfig.LAUNCHER_NAME);
}

bool MainWindow::isUpdaterEnabled() const {
  return BuildConfig.UPDATER_ENABLED;
}

namespace {
class RoundedToolTipWidget : public QWidget {
public:
  RoundedToolTipWidget()
      : QWidget(nullptr, Qt::ToolTip | Qt::FramelessWindowHint |
                             Qt::WindowTransparentForInput |
                             Qt::WindowDoesNotAcceptFocus) {
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
  }

  void showTip(const QPoint &globalPos, const QString &text) {
    m_text = text;
    QFont f(QStringLiteral("Inter"));
    f.setPixelSize(12);
    f.setWeight(QFont::DemiBold);
    setFont(f);
    QFontMetrics fm(f);
    const QSize textSize = fm.size(Qt::TextSingleLine, m_text);
    const int w = textSize.width() + 20;
    const int h = textSize.height() + 12;
    resize(w + 2, h + 2);
    move(globalPos.x(), globalPos.y() - (h + 2) / 2);
    update();
    show();
    raise();
  }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
    p.setBrush(QColor(QStringLiteral("#ffae00")));
    p.setPen(QPen(QColor(QStringLiteral("#000000")), 1.0));
    p.drawRoundedRect(r, 8.0, 8.0);
    p.setFont(font());
    p.setPen(QColor(QStringLiteral("#111827")));
    p.drawText(r, Qt::AlignCenter, m_text);
  }

private:
  QString m_text;
};

RoundedToolTipWidget *roundedToolTip() {
  static auto *tip = new RoundedToolTipWidget();
  return tip;
}
} // namespace

void MainWindow::showToolTip(const QString &text, int globalX, int globalY) {
  if (text.isEmpty()) {
    roundedToolTip()->hide();
  } else {
    roundedToolTip()->showTip(QPoint(globalX, globalY), text);
  }
}

void MainWindow::hideToolTip() {
  roundedToolTip()->hide();
}

QString MainWindow::getThemeName() const {
    return APPLICATION->settings()->get("ApplicationTheme").toString();
}

QVariantList MainWindow::getAccountMenuItems() const {
  QVariantList items;
  const auto accounts = APPLICATION->accounts();
  const auto defaultAccount = accounts->defaultAccount();

  for (int index = 0; index < accounts->count(); ++index) {
    const auto entry = accounts->at(index);
    if (!entry.isAccount || !entry.account) {
      continue;
    }

    QVariantMap item;
    item.insert("index", index);
    item.insert("text", profileInUseFilter(entry.account->profileName(),
                                           entry.account->gamerTag(),
                                           entry.account->isInUse()));
    item.insert("checked", defaultAccount == entry.account);

    const auto face = entry.account->getFace();
    if (face.isNull()) {
      item.insert("icon", getThemedIconUrl("noaccount"));
    } else {
      QByteArray imageData;
      QBuffer buffer(&imageData);
      buffer.open(QIODevice::WriteOnly);
      if (!face.save(&buffer, "PNG")) {
        qWarning() << "Failed to serialize account avatar for QML menu";
        item.insert("icon", getThemedIconUrl("noaccount"));
      } else {
        item.insert("icon", "data:image/png;base64," +
                                 QString::fromLatin1(imageData.toBase64()));
      }
    }
    items.append(item);
  }

  return items;
}

bool MainWindow::hasDefaultAccount() const {
  return bool(APPLICATION->accounts()->defaultAccount());
}

void MainWindow::setDefaultAccount(int index) {
  const auto accounts = APPLICATION->accounts();
  if (index < -1 || index >= accounts->count() ||
      (index >= 0 && !accounts->at(index).isAccount)) {
    qWarning() << "Ignoring invalid account index from QML menu:" << index;
    return;
  }

  accounts->setDefaultAccount(index == -1 ? nullptr
                                           : accounts->at(index).account);
}

void MainWindow::addInstanceToGroup(const QString &group) {
  if (group.isEmpty() || !APPLICATION->instances()->getGroups().contains(group)) {
    qWarning() << "Ignoring invalid group from QML menu:" << group;
    return;
  }
  addInstance(QString(), group);
}

void MainWindow::createGroupFromQml() {
  GroupInputDialog dialog(tr("Create group"), tr("Group name:"), QString(), this);
  if (dialog.exec() != QDialog::Accepted) {
    return;
  }

  const QString name = dialog.textValue().simplified();
  if (!name.isEmpty()) {
    APPLICATION->instances()->addGroup(name);
  }
}

void MainWindow::deleteGroupFromQml(const QString &group) {
  confirmDeleteGroup(group);
}

void MainWindow::exportSelectedInstanceToModrinth() {
  if (!m_selectedInstance) {
    return;
  }

  ModrinthExportDialog dialog(m_selectedInstance, this);
  dialog.exec();
}

void MainWindow::searchTextChanged(const QString &text) {

  if (proxymodel) {

    proxymodel->setSearchFilter(text);
  }
}

void MainWindow::sortModeChanged(int index) {

  if (index == 0) {

    APPLICATION->settings()->set("InstSortMode", "Name");

  } else if (index == 1) {

    APPLICATION->settings()->set("InstSortMode", "LastLaunch");

  } else if (index == 2) {

    APPLICATION->settings()->set("InstSortMode", "Version");
  }

  if (proxymodel) {

    proxymodel->invalidate();

    proxymodel->sort(0);
  }
}

void MainWindow::updateToolsMenu() {
  qDebug() << "updateToolsMenu: start";

  // QToolButton *exportButton = dynamic_cast<QToolButton *>(
  //     ui->instanceToolBar->widgetForAction(ui->actionExportInstance));

  // if (exportButton) {
  //   exportButton->setPopupMode(QToolButton::MenuButtonPopup);
  // }

  qDebug() << "updateToolsMenu: getting exportMenu";
  QMenu *exportMenu = ui->actionExportInstance->menu();

  if (exportMenu) {

    exportMenu->clear();

  } else {

    exportMenu = new QMenu();
  }

  exportMenu->addSeparator()->setText(tr("Format"));

  QAction *mmcExport = exportMenu->addAction(BuildConfig.LAUNCHER_NAME);

  QAction *modrinthExport = exportMenu->addAction(tr("Modrinth (WIP)"));

  connect(mmcExport, &QAction::triggered, this,

          &MainWindow::on_actionExportInstance_triggered);

  connect(modrinthExport, &QAction::triggered, [this]() {
    if (m_selectedInstance) {

      ModrinthExportDialog dlg(m_selectedInstance, this);

      dlg.exec();
    }
  });

  ui->actionExportInstance->setMenu(exportMenu);

  QToolButton *launchButton = nullptr;
  /*
  dynamic_cast<QToolButton *>(
      ui->instanceToolBar->widgetForAction(ui->actionLaunchInstance));
  */

  if (!m_selectedInstance || m_selectedInstance->isRunning()) {
    ui->actionLaunchInstance->setMenu(nullptr);
    /*
    if (launchButton) {
      launchButton->setPopupMode(QToolButton::InstantPopup);
    }
    */
    return;
  }

  QMenu *launchMenu = ui->actionLaunchInstance->menu();

  /*
  if (launchButton) {
    launchButton->setPopupMode(QToolButton::MenuButtonPopup);
  }
  */

  if (launchMenu) {

    launchMenu->clear();

  } else {

    launchMenu = new QMenu(this);
  }

  QAction *normalLaunch = launchMenu->addAction(tr("Launch"));

  connect(normalLaunch, &QAction::triggered,

          [this]() { APPLICATION->launch(m_selectedInstance, true); });

  QString profilersTitle = tr("Profilers");

  launchMenu->addSeparator()->setText(profilersTitle);

  for (auto profiler : APPLICATION->profilers().values()) {

    QAction *profilerAction = launchMenu->addAction(profiler->name());

    QString error;

    if (!profiler->check(&error)) {

      profilerAction->setDisabled(true);

      QString profilerToolTip = tr("Profiler not setup correctly. Go into "

                                   "settings, \"External Tools\".");

      profilerAction->setToolTip(profilerToolTip);

    } else {

      connect(profilerAction, &QAction::triggered, [this, profiler]() {
        APPLICATION->launch(m_selectedInstance, true, profiler.get());
      });
    }
  }

  ui->actionLaunchInstance->setMenu(launchMenu);
}

void MainWindow::updatesAllowedChanged(bool allowed) {

  if (!BuildConfig.UPDATER_ENABLED) {

    return;
  }

  ui->actionCheckUpdate->setEnabled(allowed);
}

/*

 * Assumes the sender is a QAction

 */

void MainWindow::defaultAccountChanged() {

  MinecraftAccountPtr account = APPLICATION->accounts()->defaultAccount();

  if (!account) {

    m_accountIconUrl = "";
    emit accountIconChanged();

    return;
  }

  ToastNotification::show(this,

                          tr("Account changed: %1").arg(account->gamerTag()),

                          ToastNotification::Success);

  auto face = account->getFace();

  if (face.isNull()) {

    m_accountIconUrl = "";

  } else {
    
    QByteArray byteArray;
    QBuffer buffer(&byteArray);
    buffer.open(QIODevice::WriteOnly);
    face.save(&buffer, "PNG");
    m_accountIconUrl = "data:image/png;base64," + byteArray.toBase64();
  }
  emit accountIconChanged();
}

bool MainWindow::eventFilter(QObject *obj, QEvent *ev) {

  if (obj == view) {

    if (ev->type() == QEvent::KeyPress) {

      secretEventFilter->input(ev);

      QKeyEvent *keyEvent = static_cast<QKeyEvent *>(ev);

      switch (keyEvent->key()) {

        /*

    case Qt::Key_Enter:

    case Qt::Key_Return:

        activateInstance(m_selectedInstance);

        return true;

        */

      case Qt::Key_Delete:

        on_actionDeleteInstance_triggered();

        return true;

      case Qt::Key_F5:

        refreshInstances();

        return true;

      case Qt::Key_F2:

        on_actionRenameInstance_triggered();

        return true;

      default:

        break;
      }
    }
  }

  return QMainWindow::eventFilter(obj, ev);
}

void MainWindow::updateAvailable(GoUpdate::Status status) {

  if (!APPLICATION->updatesAreAllowed()) {

    updateNotAvailable();

    return;
  }

  UpdateDialog dlg(status, this);

  UpdateAction action = (UpdateAction)dlg.exec();

  switch (action) {

  case UPDATE_LATER:

    qDebug() << "Update will be installed later.";
    if (!status.newVersion.isEmpty()) {
      m_availableUpdateVersion = status.newVersion;
      updateTitleBarText();
    }

    break;

  case UPDATE_NOW:

    m_availableUpdateVersion.clear();
    updateTitleBarText();
    downloadUpdates(status);

    break;
  }
}

void MainWindow::updateNotAvailable() {

  UpdateDialog dlg(false, this);

  dlg.exec();
}

QList<int> stringToIntList(const QString &string) {

  QStringList split = string.split(',', Qt::SkipEmptyParts);

  QList<int> out;

  for (int i = 0; i < split.size(); ++i) {

    out.append(split.at(i).toInt());
  }

  return out;
}

QString intListToString(const QList<int> &list) {

  QStringList slist;

  for (int i = 0; i < list.size(); ++i) {

    slist.append(QString::number(list.at(i)));
  }

  return slist.join(',');
}

void MainWindow::notificationsChanged() {

  QList<NotificationChecker::NotificationEntry> entries =

      m_notificationChecker->notificationEntries();

  QList<int> shownNotifications = stringToIntList(

      APPLICATION->settings()->get("ShownNotifications").toString());

  for (auto it = entries.begin(); it != entries.end(); ++it) {

    NotificationChecker::NotificationEntry entry = *it;

    if (!shownNotifications.contains(entry.id)) {

      NotificationDialog dialog(entry, this);

      if (dialog.exec() == NotificationDialog::DontShowAgain) {

        shownNotifications.append(entry.id);
      }
    }
  }

  APPLICATION->settings()->set("ShownNotifications",

                               intListToString(shownNotifications));
}

void MainWindow::downloadUpdates(GoUpdate::Status status) {

  if (!APPLICATION->updatesAreAllowed()) {

    return;
  }

  if (status.isGitHubRelease && status.assetDownloadUrl.isEmpty()) {
    if (!status.releaseHtmlUrl.isEmpty()) {
      DesktopServices::openUrl(QUrl(status.releaseHtmlUrl));
    }
    return;
  }

  qDebug() << "Downloading updates.";

  ProgressDialog updateDlg(this);

  status.rootPath = APPLICATION->root();

  QString baseUpdateDir = status.isGitHubRelease
      ? FS::PathCombine(QStandardPaths::writableLocation(QStandardPaths::TempLocation), "WerkLauncher-update")
      : FS::PathCombine(APPLICATION->root(), "update");
  auto dlPath = FS::PathCombine(baseUpdateDir, "XXXXXX");

  if (!FS::ensureFilePathExists(dlPath)) {

    CustomMessageBox::selectable(

        this, tr("Error"),

        tr("Couldn't create folder for update downloads:\n%1").arg(dlPath),

        QMessageBox::Warning)

        ->show();
  }

  GoUpdate::DownloadTask updateTask(APPLICATION->network(), status, dlPath,

                                    &updateDlg);

  // If the task succeeds, install the updates.

  if (updateDlg.execWithTask(&updateTask)) {

    if (status.isGitHubRelease) {
      applyGitHubUpdate(updateTask.downloadedAssetPath(), status);
      return;
    }

    /**

     * NOTE: This disables launching instances until the update either succeeds

     * (and this process exits) or the update fails (and the control leaves this

     * scope).

     */

    APPLICATION->updateIsRunning(true);

    UpdateController update(this, APPLICATION->root(),

                            updateTask.updateFilesDir(),

                            updateTask.operations());

    update.installUpdates();

    APPLICATION->updateIsRunning(false);

  } else {

    CustomMessageBox::selectable(this, tr("Error"), updateTask.failReason(),

                                 QMessageBox::Warning)

        ->show();
  }
}

void MainWindow::applyGitHubUpdate(const QString &assetPath,
                                   const GoUpdate::Status &status) {
  if (assetPath.isEmpty() || !QFileInfo::exists(assetPath)) {
    CustomMessageBox::selectable(
        this, tr("Update Error"),
        tr("Downloaded update file could not be found:\n%1").arg(assetPath),
        QMessageBox::Warning)
        ->show();
    return;
  }

#ifdef Q_OS_WIN
  if (assetPath.endsWith(".exe", Qt::CaseInsensitive)) {
    const QString nativeInstaller = QDir::toNativeSeparators(assetPath);
    const QString nativeAppDir =
        QDir::toNativeSeparators(QCoreApplication::applicationDirPath());
    const QString params = QString(
        "/SILENT /SUPPRESSMSGBOXES /CLOSEAPPLICATIONS /DIR=\"%1\" /AUTORESTART=1")
                               .arg(nativeAppDir);

    qDebug() << "Launching Windows update installer:" << nativeInstaller
             << params;

    std::wstring wInstaller = nativeInstaller.toStdWString();
    std::wstring wParams = params.toStdWString();
    std::wstring wDir = nativeAppDir.toStdWString();

    HINSTANCE res = ShellExecuteW(nullptr, L"open", wInstaller.c_str(),
                                  wParams.c_str(), wDir.c_str(), SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(res) > 32) {
      qApp->quit();
    } else {
      CustomMessageBox::selectable(
          this, tr("Update Error"),
          tr("Failed to launch installer. Opening update folder instead."),
          QMessageBox::Warning)
          ->show();
      DesktopServices::openDirectory(QFileInfo(assetPath).absolutePath());
    }
    return;
  }

  if (assetPath.endsWith(".zip", Qt::CaseInsensitive)) {
    const QString stageDir =
        FS::PathCombine(QFileInfo(assetPath).absolutePath(), "extracted");
    FS::deletePath(stageDir);
    if (!MMCZip::extractDir(assetPath, stageDir).has_value()) {
      CustomMessageBox::selectable(
          this, tr("Update Error"),
          tr("Failed to extract update archive:\n%1").arg(assetPath),
          QMessageBox::Warning)
          ->show();
      return;
    }

    QString sourceDir = stageDir;
    QDir extractedRoot(stageDir);
    const QFileInfoList topEntries = extractedRoot.entryInfoList(
        QDir::NoDotAndDotDot | QDir::AllEntries);
    if (topEntries.size() == 1 && topEntries.first().isDir()) {
      sourceDir = topEntries.first().absoluteFilePath();
    }

    const QString scriptPath = FS::PathCombine(
        QDir::tempPath(),
        QString("werklauncher_update_%1.bat")
            .arg(QCoreApplication::applicationPid()));
    const QString nativeSource = QDir::toNativeSeparators(sourceDir);
    const QString nativeTarget =
        QDir::toNativeSeparators(QCoreApplication::applicationDirPath());
    const QString nativeExe =
        QDir::toNativeSeparators(QCoreApplication::applicationFilePath());

    QFile scriptFile(scriptPath);
    if (scriptFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
      const QString bat =
          QString("@echo off\r\n"
                  "ping 127.0.0.1 -n 3 >nul\r\n"
                  "xcopy /E /Y /I /Q \"%1\\*\" \"%2\\\"\r\n"
                  "start \"\" \"%3\"\r\n"
                  "rmdir /S /Q \"%4\" >nul 2>&1\r\n"
                  "del \"%%~f0\" >nul 2>&1\r\n")
              .arg(nativeSource, nativeTarget, nativeExe,
                   QDir::toNativeSeparators(QFileInfo(assetPath).absolutePath()));
      scriptFile.write(bat.toUtf8());
      scriptFile.close();

      if (QProcess::startDetached("cmd.exe", {"/C", scriptPath})) {
        qApp->quit();
        return;
      }
    }
  }
#elif defined(Q_OS_LINUX)
  if (assetPath.endsWith(".AppImage", Qt::CaseInsensitive) &&
      qEnvironmentVariableIsSet("APPIMAGE")) {
    const QString targetAppImage = qEnvironmentVariable("APPIMAGE");
    const QString stagingPath = targetAppImage + ".new";
    QFile::remove(stagingPath);
    if (QFile::copy(assetPath, stagingPath)) {
      QFile::setPermissions(
          stagingPath, QFile::permissions(stagingPath) | QFile::ExeUser |
                           QFile::ExeGroup | QFile::ExeOther);
      QFile::remove(targetAppImage);
      if (QFile::rename(stagingPath, targetAppImage)) {
        QProcess::startDetached(targetAppImage, qApp->arguments().mid(1));
        qApp->quit();
        return;
      }
    }
  }
#endif

  // Fallback for macOS DMG, Linux .deb, or unknown package formats
  if (!DesktopServices::openFile(assetPath)) {
    if (!status.releaseHtmlUrl.isEmpty()) {
      DesktopServices::openUrl(QUrl(status.releaseHtmlUrl));
    }
  }
}

namespace {

template <typename T> T non_stupid_abs(T in) {

  if (in < 0)

    return -in;

  return in;
}

} // namespace

void MainWindow::runModalTask(Task *task) {

  connect(task, &Task::failed, [this](QString reason) {
    CustomMessageBox::selectable(this, tr("Error"), reason,

                                 QMessageBox::Critical)

        ->show();
  });

  connect(task, &Task::succeeded, [this, task]() {
    QStringList warnings = task->warnings();

    if (warnings.count()) {

      CustomMessageBox::selectable(this, tr("Warnings"), warnings.join('\n'),

                                   QMessageBox::Warning)

          ->show();
    }
  });

  ProgressDialog loadDialog(this);

  loadDialog.setSkipButton(true, tr("Abort"));

  loadDialog.execWithTask(task);
}

void MainWindow::instanceFromInstanceTask(InstanceTask *rawTask) {

  unique_qobject_ptr<Task> task(

      APPLICATION->instances()->wrapInstanceTask(rawTask));

  runModalTask(task.get());
}

void MainWindow::on_actionCopyInstance_triggered() {

  if (!m_selectedInstance)

    return;

  CopyInstanceDialog copyInstDlg(m_selectedInstance, this);

  if (!copyInstDlg.exec())

    return;

  auto copyTask =

      new InstanceCopyTask(m_selectedInstance, copyInstDlg.shouldCopySaves(),

                           copyInstDlg.shouldKeepPlaytime());

  copyTask->setName(copyInstDlg.instName());

  copyTask->setGroup(copyInstDlg.instGroup());

  copyTask->setIcon(copyInstDlg.iconKey());

  unique_qobject_ptr<Task> task(

      APPLICATION->instances()->wrapInstanceTask(copyTask));

  runModalTask(task.get());
}

void MainWindow::finalizeInstance(InstancePtr inst) {

  view->updateGeometries();

  setSelectedInstanceById(inst->id());

  if (APPLICATION->accounts()->anyAccountIsValid()) {

    ProgressDialog loadDialog(this);

    auto update = inst->createUpdateTask(Net::Mode::Online);

    connect(update.get(), &Task::failed, [this](QString reason) {
      QString error = QString("Instance load failed: %1").arg(reason);

      CustomMessageBox::selectable(this, tr("Error"), error,

                                   QMessageBox::Warning)

          ->show();
    });

    if (update) {

      loadDialog.setSkipButton(true, tr("Abort"));

      loadDialog.execWithTask(update.get());
    }

  } else {

    CustomMessageBox::selectable(

        this, tr("Error"),

        tr("The launcher cannot download Minecraft or update instances unless "

           "you have at least "

           "one account added.\nPlease add your Mojang or Minecraft account."),

        QMessageBox::Warning)

        ->show();
  }
}

void MainWindow::addInstance(QString url, QString forcedGroup) {
  QString groupName = forcedGroup;

  if (groupName.isEmpty()) {
    QObject *obj = sender();
    QAction *action = qobject_cast<QAction *>(obj);
    if (action) {
      const auto data = action->data().toMap();
      if (data.contains("group")) {
        groupName = data.value("group").toString();
      }
    }
  }

  if (groupName.isEmpty()) {

    groupName =

        APPLICATION->settings()->get("LastUsedGroupForNewInstance").toString();
  }

  NewInstanceDialog newInstDlg(groupName, url, this);

  if (!newInstDlg.exec())

    return;

  APPLICATION->settings()->set("LastUsedGroupForNewInstance",

                               newInstDlg.instGroup());

  InstanceTask *creationTask = newInstDlg.extractTask();

  if (creationTask) {

    instanceFromInstanceTask(creationTask);
  }
}

void MainWindow::on_actionAddInstance_triggered() { addInstance(); }

void MainWindow::droppedURLs(QList<QUrl> urls) {

  for (auto &url : urls) {

    ToastNotification::show(this, tr("Processing dropped content..."),

                            ToastNotification::Info);

    if (url.isLocalFile()) {

      addInstance(url.toLocalFile());

    } else {

      addInstance(url.toString());
    }

    // Only process one dropped file...

    break;
  }
}

void MainWindow::droppedURLsOnIndex(QList<QUrl> urls, QModelIndex index) {

  QString id = index.data(InstanceList::InstanceIDRole).toString();

  InstancePtr inst = APPLICATION->instances()->getInstanceById(id);

  if (!inst)

    return;

  QString modsFolder = inst->modsRoot();

  bool addedAny = false;

  for (auto &url : urls) {

    if (url.isLocalFile()) {

      QString path = url.toLocalFile();

      QFileInfo fi(path);

      if (fi.suffix().compare("jar", Qt::CaseInsensitive) == 0 ||

          fi.suffix().compare("zip", Qt::CaseInsensitive) == 0) {

        if (!FS::ensureFilePathExists(modsFolder))

          continue;

        QString target = QDir(modsFolder).absoluteFilePath(fi.fileName());

        if (QFile::copy(path, target)) {

          addedAny = true;
        }

      } else {

        addInstance(path);
      }
    }
  }

  if (addedAny) {

    ToastNotification::show(this, tr("Mods added to %1").arg(inst->name()),

                            ToastNotification::Success);
  }
}

void MainWindow::on_actionTELEGRAM_triggered() {
  DesktopServices::openUrl(QUrl(BuildConfig.TELEGRAM_URL));
}

void MainWindow::on_actionPatreon_triggered() {
  DesktopServices::openUrl(QUrl(BuildConfig.PATREON_URL));
}

void MainWindow::on_actionMoreNews_triggered() {
  DesktopServices::openUrl(QUrl(BuildConfig.NEWS_URL));
}

void MainWindow::newsButtonClicked() { on_actionMoreNews_triggered(); }

void MainWindow::on_actionLaunchInstanceOffline_triggered() {
  if (m_selectedInstance) {
    APPLICATION->launch(m_selectedInstance, false);
  }
}

void MainWindow::updateNewsLabel() {
  // news feature stub
}

void MainWindow::on_actionDISCORD_triggered() {
  DesktopServices::openUrl(QUrl(BuildConfig.DISCORD_URL));
}

void MainWindow::on_actionChangeInstIcon_triggered() {

  if (!m_selectedInstance)

    return;

  IconPickerDialog dlg(this);

  dlg.execWithSelection(m_selectedInstance->iconKey());

  if (dlg.result() == QDialog::Accepted) {

    m_selectedInstance->setIconKey(dlg.selectedIconKey);

    auto icon = APPLICATION->icons()->getIcon(dlg.selectedIconKey);

    ui->actionChangeInstIcon->setIcon(icon);

    // ui->changeIconButton->setIcon(icon);
  }
}

void MainWindow::iconUpdated(QString icon) {
  if (icon == m_currentInstIcon) {
    auto icon = APPLICATION->icons()->getIcon(m_currentInstIcon);
    ui->actionChangeInstIcon->setIcon(icon);
    // ui->changeIconButton->setIcon(icon);
  }
}

void MainWindow::updateInstanceToolIcon(QString new_icon) {
  m_currentInstIcon = new_icon;
  auto icon = APPLICATION->icons()->getIcon(m_currentInstIcon);
  ui->actionChangeInstIcon->setIcon(icon);
  // ui->changeIconButton->setIcon(icon);
}

void MainWindow::setSelectedInstanceById(const QString &id) {

  if (id.isNull())

    return;

  const QModelIndex index = APPLICATION->instances()->getInstanceIndexById(id);

  if (index.isValid()) {

    QModelIndex selectionIndex = proxymodel->mapFromSource(index);

    view->selectionModel()->setCurrentIndex(

        selectionIndex, QItemSelectionModel::ClearAndSelect);

    updateStatusCenter();
  }
}

void MainWindow::on_actionChangeInstGroup_triggered() {

  if (!m_selectedInstance)

    return;

  bool ok = false;

  InstanceId instId = m_selectedInstance->id();

  QString name(APPLICATION->instances()->getInstanceGroup(instId));

  auto groups = APPLICATION->instances()->getGroups();

  groups.insert(0, "");

  groups.sort(Qt::CaseInsensitive);

  int foo = groups.indexOf(name);

  name = QInputDialog::getItem(this, tr("Group name"),

                               tr("Enter a new group name."), groups, foo, true,

                               &ok);

  name = name.simplified();

  if (ok) {

    APPLICATION->instances()->setInstanceGroup(instId, name);
  }
}

void MainWindow::deleteGroup() {

  QObject *obj = sender();

  if (!obj)

    return;

  QAction *action = qobject_cast<QAction *>(obj);

  if (!action)

    return;

  auto map = action->data().toMap();

  if (!map.contains("group"))

    return;

  confirmDeleteGroup(map.value("group").toString());
}

void MainWindow::confirmDeleteGroup(const QString &groupName) {
  if (groupName.isEmpty()) {
    return;
  }

  const auto reply = QMessageBox::question(
      this, tr("Delete group"),
      tr("Are you sure you want to delete the group %1").arg(groupName),
      QMessageBox::Yes | QMessageBox::No);

  if (reply == QMessageBox::Yes) {
    APPLICATION->instances()->deleteGroup(groupName);
  }
}

void MainWindow::on_actionViewInstanceFolder_triggered() {

  DesktopServices::openDirectory(

      APPLICATION->settings()->get("InstanceDir").toString());
}

void MainWindow::refreshInstances() { APPLICATION->instances()->loadList(); }



void MainWindow::on_actionConfig_Folder_triggered() {

  if (m_selectedInstance) {

    QString str = m_selectedInstance->instanceConfigFolder();

    DesktopServices::openDirectory(QDir(str).absolutePath());
  }
}

void MainWindow::checkForUpdates() {

  if (BuildConfig.UPDATER_ENABLED) {

    auto updater = APPLICATION->updateChecker();

    updater->checkForUpdate(true);

  } else {

    qWarning() << "Updater not set up. Cannot check for updates.";
  }
}

void MainWindow::on_actionSettings_triggered() {

  APPLICATION->ShowGlobalSettings(this, "global-settings");
}

void MainWindow::globalSettingsClosed() {
  updateCachedBackground();
  update();

  // FIXME: quick HACK to make this work. improve, optimize.

  APPLICATION->instances()->loadList();

  proxymodel->invalidate();

  proxymodel->sort(0);

  updateToolsMenu();
  emit accentColorChanged();
  updateStatusCenter();

  update();
}

void MainWindow::on_actionInstanceSettings_triggered() {

  APPLICATION->showInstanceWindow(m_selectedInstance, "settings");
}

void MainWindow::on_actionEditInstNotes_triggered() {

  APPLICATION->showInstanceWindow(m_selectedInstance, "notes");
}

void MainWindow::on_actionWorlds_triggered() {

  APPLICATION->showInstanceWindow(m_selectedInstance, "worlds");
}

void MainWindow::on_actionMods_triggered() {

  APPLICATION->showInstanceWindow(m_selectedInstance, "mods");
}

void MainWindow::on_actionEditInstance_triggered() {

  APPLICATION->showInstanceWindow(m_selectedInstance);
}

void MainWindow::on_actionScreenshots_triggered() {

  APPLICATION->showInstanceWindow(m_selectedInstance, "screenshots");
}

void MainWindow::on_actionManageAccounts_triggered() {

  APPLICATION->ShowAccountsDialog(this);
}

void MainWindow::on_actionStatistics_triggered() {
    StatisticsDialog dialog(this);
    dialog.exec();
}

void MainWindow::on_actionDonatello_triggered() {
  DesktopServices::openUrl(QUrl("https://donatello.to/Airlii"));
}

void MainWindow::on_actionMonobank_triggered() {
  DesktopServices::openUrl(QUrl("https://send.monobank.ua/jar/6f9Up3ZVZ6"));
}

void MainWindow::on_actionAbout_triggered() {

  AboutDialog dialog(this);

  dialog.exec();
}

void MainWindow::on_actionDeleteInstance_triggered() {

  if (!m_selectedInstance) {

    return;
  }

  auto id = m_selectedInstance->id();

  auto response = CustomMessageBox::warning(
                      this, tr("CAREFUL!"),
                      tr("About to delete: %1\nThis is permanent and will "
                         "completely delete the instance.\n\nAre you sure?")
                          .arg(m_selectedInstance->name()),
                      QMessageBox::Yes | QMessageBox::No,
                      QMessageBox::No);

  if (response == QMessageBox::Yes) {

    APPLICATION->instances()->deleteInstance(id);
  }
}

void MainWindow::on_actionExportInstance_triggered() {

  if (m_selectedInstance) {

    ExportInstanceDialog dlg(m_selectedInstance, this);

    dlg.exec();
  }
}

void MainWindow::on_actionRenameInstance_triggered() {

  if (m_selectedInstance) {

    view->edit(view->currentIndex());
  }
}

void MainWindow::on_actionViewSelectedInstFolder_triggered() {

  if (m_selectedInstance) {

    QString str = m_selectedInstance->instanceRoot();

    DesktopServices::openDirectory(QDir(str).absolutePath());
  }
}

void MainWindow::on_actionViewSelectedMCFolder_triggered() {

  if (m_selectedInstance) {

    QString str = m_selectedInstance->gameRoot();

    if (!FS::ensureFilePathExists(str)) {

      // TODO: report error

      return;
    }

    DesktopServices::openDirectory(QDir(str).absolutePath());
  }
}

void MainWindow::on_actionViewSelectedModsFolder_triggered() {

  if (m_selectedInstance) {

    QString str = m_selectedInstance->modsRoot();

    if (!FS::ensureFilePathExists(str)) {

      // TODO: report error

      return;
    }

    DesktopServices::openDirectory(QDir(str).absolutePath());
  }
}

void MainWindow::updateCachedBackground() {
  auto bgPath = APPLICATION->settings()->get("CustomBackgroundImage").toString();
  if (bgPath.isEmpty() || !QFile::exists(bgPath)) {
    m_cachedBackground = QPixmap();
    return;
  }
  
  QPixmap pix(bgPath);
  if (pix.isNull()) {
    m_cachedBackground = QPixmap();
    return;
  }
  
  // Scale to window size
  m_cachedBackground = pix.scaled(this->size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
  
  // Blur if enabled (using fast downscale/upscale trick)
  if (APPLICATION->settings()->get("CustomBackgroundBlur").toBool()) {
    m_cachedBackground = m_cachedBackground.scaled(m_cachedBackground.size() / 16, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                                           .scaled(m_cachedBackground.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
  }
}

void MainWindow::paintEvent(QPaintEvent *event) {
  QMainWindow::paintEvent(event);
  if (!m_cachedBackground.isNull()) {
    QPainter painter(this);
    // Center crop the background
    int x = (m_cachedBackground.width() - this->width()) / 2;
    int y = (m_cachedBackground.height() - this->height()) / 2;
    painter.drawPixmap(0, 0, m_cachedBackground, x, y, this->width(), this->height());
    
    // Apply dimming overlay
    double opacity = APPLICATION->settings()->get("CustomBackgroundOpacity").toDouble();
    QColor overlayColor = palette().color(QPalette::Window).lightness() < 128 ? QColor(26, 26, 27) : QColor(255, 255, 255);
    overlayColor.setAlphaF(1.0 - opacity);
    painter.fillRect(this->rect(), overlayColor);
  }
}

void MainWindow::resizeEvent(QResizeEvent *event) {
  QMainWindow::resizeEvent(event);
  updateCachedBackground();
}

void MainWindow::closeEvent(QCloseEvent *event) {

  // Save the window state and geometry.

  APPLICATION->settings()->set("MainWindowState", saveState().toBase64());

  APPLICATION->settings()->set("MainWindowGeometry", saveGeometry().toBase64());

  if (m_trayIcon) {
      m_trayIcon->hide();
  }

  event->accept();

  emit isClosing();
}

void MainWindow::changeEvent(QEvent *event) {
  if (event->type() == QEvent::LanguageChange) {
    retranslateUi();
  } else if (event->type() == QEvent::PaletteChange) {
    auto icon = APPLICATION->getThemedIcon("logo");
    setWindowIcon(icon);
    if (m_trayIcon) {
        m_trayIcon->setIcon(icon);
    }
  } else if (event->type() == QEvent::ActivationChange) {
#ifdef Q_OS_WIN
    if (isActiveWindow()) {
      // When returning from a modal dialog, Qt may have stripped WS_THICKFRAME.
      // Re-apply it to ensure window resizing still works.
      HWND hwnd = (HWND)winId();
      LONG style = GetWindowLong(hwnd, GWL_STYLE);
      if ((style & WS_THICKFRAME) == 0) {
        qDebug() << "ActivationChange: WS_THICKFRAME was MISSING, restoring. style=" << Qt::hex << style;
        SetWindowLong(hwnd, GWL_STYLE, style | WS_THICKFRAME | WS_CAPTION | WS_MAXIMIZEBOX | WS_MINIMIZEBOX);
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
      }
    }
#endif
  } else if (event->type() == QEvent::WindowStateChange) {
    auto titleBar = findChild<CustomTitleBar *>();
    if (titleBar) {
      titleBar->updateMaximizeIcon();
    }

    this->setContentsMargins(0, 0, 0, 0);

    if (isMinimized()) {
      APPLICATION->trimMemory();
      if (APPLICATION->settings()->get("MinimizeToTray").toBool()) {
        if (m_trayIcon && m_trayIcon->isVisible()) {
          QTimer::singleShot(0, this, &QWidget::hide);
          event->ignore();
          return;
        }
      }
    }
  }
  QMainWindow::changeEvent(event);
}

void MainWindow::instanceActivated(QModelIndex index) {

  if (!index.isValid())

    return;

  QString id = index.data(InstanceList::InstanceIDRole).toString();

  InstancePtr inst = APPLICATION->instances()->getInstanceById(id);

  if (!inst)

    return;

  ToastNotification::show(this, tr("Launching %1...").arg(inst->name()),

                          ToastNotification::Info);

  activateInstance(inst);
}

void MainWindow::on_actionLaunchInstance_triggered() {

  if (!m_selectedInstance) {

    return;
  }

  if (m_selectedInstance->isRunning()) {

    APPLICATION->kill(m_selectedInstance);

  } else {

    APPLICATION->launch(m_selectedInstance);
  }
}

void MainWindow::on_actionCreateShortcut_triggered() {

  if (m_selectedInstance) {

    CreateShortcutDialog(this, m_selectedInstance).exec();
  }
}

void MainWindow::activateInstance(InstancePtr instance) {

  APPLICATION->launch(instance);
}

void MainWindow::taskEnd() {

  QObject *sender = QObject::sender();

  if (sender == m_versionLoadTask)

    m_versionLoadTask = NULL;

  sender->deleteLater();
}

void MainWindow::startTask(Task *task) {

  connect(task, SIGNAL(succeeded()), SLOT(taskEnd()));

  connect(task, SIGNAL(failed(QString)), SLOT(taskEnd()));

  task->start();
}

void MainWindow::instanceChanged(const QModelIndex &current,

                                 const QModelIndex &previous) {

  if (!current.isValid()) {

    APPLICATION->settings()->set("SelectedInstance", QString());

    selectionBad();

    return;
  }

  QString id = current.data(InstanceList::InstanceIDRole).toString();

  m_selectedInstance = APPLICATION->instances()->getInstanceById(id);

  if (m_selectedInstance) {



    qDebug() << "instanceChanged: checking isRunning";
    if (m_selectedInstance->isRunning()) {

      ui->actionLaunchInstance->setEnabled(true);

      ui->setLaunchAction(true);

    } else {

      ui->actionLaunchInstance->setEnabled(m_selectedInstance->canLaunch());

      ui->setLaunchAction(false);
    }

    qDebug() << "instanceChanged: setEnabled export";
    ui->actionExportInstance->setEnabled(m_selectedInstance->canExport());

    // ui->renameButton->setText(m_selectedInstance->name());

    qDebug() << "instanceChanged: updateStatusCenter";



    qDebug() << "instanceChanged: updateInstanceToolIcon";
    updateInstanceToolIcon(m_selectedInstance->iconKey());

    qDebug() << "instanceChanged: updateToolsMenu";
    updateToolsMenu();
    qDebug() << "instanceChanged: updateToolsMenu done";

    APPLICATION->settings()->set("SelectedInstance", m_selectedInstance->id());

  } else {



    APPLICATION->settings()->set("SelectedInstance", QString());

    selectionBad();

    return;
  }
}

void MainWindow::instanceSelectRequest(QString id) {

  setSelectedInstanceById(id);
}

void MainWindow::instanceDataChanged(const QModelIndex &topLeft,

                                     const QModelIndex &bottomRight) {

  auto current = view->selectionModel()->currentIndex();

  QItemSelection test(topLeft, bottomRight);

  if (test.contains(current)) {

    instanceChanged(current, current);
  }
}

void MainWindow::selectionBad() {

  // start by reseting everything...

  m_selectedInstance = nullptr;

  statusBar()->clearMessage();



  // ui->renameButton->setText(tr("Rename Instance"));

  updateInstanceToolIcon("logo");

  // ...and then see if we can enable the previously selected instance

  setSelectedInstanceById(

      APPLICATION->settings()->get("SelectedInstance").toString());
}

void MainWindow::checkInstancePathForProblems() {

  QString instanceFolder =

      APPLICATION->settings()->get("InstanceDir").toString();

  if (FS::checkProblemticPathJava(QDir(instanceFolder))) {

    QMessageBox warning(this);

    warning.setText(tr("Your instance folder contains \'!\' and this is known "

                       "to cause Java problems!"));

    warning.setInformativeText(

        tr("You have now two options: <br/>"

           " - change the instance folder in the settings <br/>"

           " - move this installation of %1 to a different folder")

            .arg(BuildConfig.LAUNCHER_NAME));

    warning.setDefaultButton(QMessageBox::Ok);

    warning.exec();
  }

  auto tempFolderText = tr("This is a problem: <br/>"

                           " - The launcher will likely be deleted without "

                           "warning by the operating system <br/>"

                           " - close the launcher now and extract it to a real "

                           "location, not a temporary folder");

  QString pathfoldername = QDir(instanceFolder).absolutePath();

  if (pathfoldername.contains("Rar$", Qt::CaseInsensitive)) {

    QMessageBox warning(this);

    warning.setText(tr("Your instance folder contains \'Rar$\' - that means "

                       "you haven't extracted the launcher archive!"));

    warning.setInformativeText(tempFolderText);

    warning.setDefaultButton(QMessageBox::Ok);

    warning.exec();

  } else if (pathfoldername.startsWith(QDir::tempPath()) ||

             pathfoldername.contains("/TempState/")) {

    QMessageBox warning(this);

    warning.setText(tr("Your instance folder is in a temporary folder: \'%1\'!")

                        .arg(QDir::tempPath()));

    warning.setInformativeText(tempFolderText);

    warning.setDefaultButton(QMessageBox::Ok);

    warning.exec();
  }
}

void MainWindow::updateStatusCenter() {
  // Removed, playtime moved to Statistics dialog
}

void MainWindow::showEvent(QShowEvent *event) {
  QMainWindow::showEvent(event);
  if (m_titleBar) {
    m_titleBar->updateMaximizeIcon();
  }
}

bool MainWindow::nativeEvent(const QByteArray &eventType, void *message,
                             qintptr *result) {
#ifdef Q_OS_WIN
  MSG *msg = static_cast<MSG *>(message);
  if (msg->message == WM_NCCALCSIZE && msg->wParam) {
    if (IsZoomed(msg->hwnd)) {
      NCCALCSIZE_PARAMS *params = (NCCALCSIZE_PARAMS *)msg->lParam;
      int borderWidth = GetSystemMetrics(SM_CXPADDEDBORDER) + GetSystemMetrics(SM_CXSIZEFRAME);
      
      params->rgrc[0].top += borderWidth;
      params->rgrc[0].left += borderWidth;
      params->rgrc[0].right -= borderWidth;
      params->rgrc[0].bottom -= borderWidth;
    }
    *result = 0;
    return true;
  }

  if (msg->message == WM_GETMINMAXINFO) {
    MINMAXINFO *mmi = (MINMAXINFO *)msg->lParam;
    HMONITOR monitor = MonitorFromWindow(msg->hwnd, MONITOR_DEFAULTTONEAREST);
    if (monitor) {
      MONITORINFO monitorInfo;
      monitorInfo.cbSize = sizeof(MONITORINFO);
      if (GetMonitorInfo(monitor, &monitorInfo)) {
        mmi->ptMaxPosition.x = monitorInfo.rcWork.left - monitorInfo.rcMonitor.left;
        mmi->ptMaxPosition.y = monitorInfo.rcWork.top - monitorInfo.rcMonitor.top;
        mmi->ptMaxSize.x = monitorInfo.rcWork.right - monitorInfo.rcWork.left;
        mmi->ptMaxSize.y = monitorInfo.rcWork.bottom - monitorInfo.rcWork.top;
      }
    }
    mmi->ptMinTrackSize.x = 640;
    mmi->ptMinTrackSize.y = 480;
    mmi->ptMaxTrackSize.x = 99999;
    mmi->ptMaxTrackSize.y = 99999;
    *result = 0;
    return true;
  }

  if (msg->message == WM_SIZE) {
    auto titleBar = findChild<CustomTitleBar *>();
    if (titleBar) {
      titleBar->setMaximizedState(msg->wParam == SIZE_MAXIMIZED);
      titleBar->updateMaximizeIcon();
    }
  }

  if (msg->message == WM_STYLECHANGING && msg->wParam == GWL_STYLE) {
    STYLESTRUCT *ss = (STYLESTRUCT *)msg->lParam;
    ss->styleNew |= (WS_THICKFRAME | WS_CAPTION | WS_MAXIMIZEBOX | WS_MINIMIZEBOX);
  }

  // Helper lambda: compute which edge the cursor is near (screen coords)
#endif
  return QMainWindow::nativeEvent(eventType, message, result);
}

void MainWindow::on_actionREDDIT_triggered() {
  DesktopServices::openUrl(QUrl(BuildConfig.SUBREDDIT_URL));
}

void MainWindow::handleTrayIconActivation(
    QSystemTrayIcon::ActivationReason reason) {
  if (reason == QSystemTrayIcon::Trigger ||
      reason == QSystemTrayIcon::DoubleClick) {
    if (isVisible()) {
      hide();
    } else {
      showNormal();
      activateWindow();
    }
  }
}

void MainWindow::onCatToggled(bool) {
  // Hidden feature
}

void MainWindow::setCatBackground(bool) {
  // Hidden feature
}

void MainWindow::showFriendsDialog() {
  FriendsDialog dlg(this);
  dlg.exec();
}
