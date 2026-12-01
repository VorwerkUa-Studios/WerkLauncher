; WerkLauncher Inno Setup Script
; ==============================
; Встановіть Inno Setup 6 перед компіляцією цього скрипта

#define MyAppName "WerkLauncher"
#ifndef MyAppVersion
#define MyAppVersion "1.1.5"
#endif
#define MyAppPublisher "Vorwerkua Studio"
#define MyAppURL "https://werklauncher.com"
#define MyAppExeName "WerkLauncher.exe"

; Шлях до скомпільованого Release білда
#ifndef BuildDir
#define BuildDir "out\build\x64-Release"
#endif

[Setup]
; Унікальний ID додатку (не змінювати для майбутніх оновлень!)
AppId={{E6F7C8A9-2B3D-4A5B-9C8D-7E6F5A4B3C2D}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}

; Осучаснення вигляду
WizardStyle=modern
WizardSizePercent=110
DisableWelcomePage=no

; Шлях за замовчуванням
DefaultDirName={autopf}\{#MyAppName}
; Назва теки в меню Пуск
DefaultGroupName={#MyAppName}

; Де зберігати готовий інсталятор
OutputDir=out\installer
OutputBaseFilename=WerkLauncher_Setup_{#MyAppVersion}

; Іконка інсталятора (той самий що і в програми)
SetupIconFile=branding\WerkLauncher.ico
UninstallDisplayIcon={app}\{#MyAppExeName}

; -------- КАСТОМІЗАЦІЯ ДИЗАЙНУ --------
; Розміри для зображень:
; 1. WizardImageFile: 164x314 пікселів (велика картинка зліва на першому екрані)
; 2. WizardSmallImageFile: 55x55 пікселів (маленьке лого справа зверху на інших екранах)
;
; Формат МАЄ БУТИ .bmp (Bitmap)!
; Окремо розкоментуйте ці рядки, коли створите зображення:
;
WizardImageFile=branding\installer_sidebar.bmp
WizardSmallImageFile=branding\installer_header.bmp
; --------------------------------------

; Ліцензія
LicenseFile=COPYING.md

; Сучасний стиль сторінок
Compression=lzma2/ultra64
SolidCompression=yes
CloseApplications=yes
CloseApplicationsFilter=WerkLauncher.exe
RestartApplications=yes

[Languages]
; Вбудований український та англійський переклад інсталятора
Name: "ukrainian"; MessagesFile: "compiler:Languages\Ukrainian.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Messages]
ukrainian.WelcomeLabel1=Ласкаво просимо до встановлення WerkLauncher
ukrainian.WelcomeLabel2=Ця програма встановить WerkLauncher на ваш комп'ютер.%n%nСучасний, швидкий та оптимізований лаунчер Minecraft з підтримкою модпаків, QML-інтерфейсом та покращеною швидкодією.%n%nРекомендується закрити інші програми перед продовженням.
ukrainian.FinishedHeadingLabel=Встановлення WerkLauncher завершено!
ukrainian.FinishedLabel=WerkLauncher успішно встановлено на ваш комп'ютер.%n%nНатисніть «Завершити», щоб вийти з програми встановлення та запустити гру.
ukrainian.SelectDirBrowseLabel=Натисніть «Огляд», щоб вибрати іншу теку:
ukrainian.ReadyLabel2a=Натисніть «Встановити», щоб розпочати процес інсталяції.

english.WelcomeLabel1=Welcome to WerkLauncher Setup
english.WelcomeLabel2=This will install WerkLauncher on your computer.%n%nFast, modern, and optimized Minecraft launcher with modpack support and sleek QML interface.%n%nIt is recommended to close other applications before continuing.
english.FinishedHeadingLabel=WerkLauncher Setup Completed!
english.FinishedLabel=WerkLauncher has been successfully installed on your computer.%n%nClick Finish to exit Setup and launch the game.
english.SelectDirBrowseLabel=Click Browse to choose another folder:
english.ReadyLabel2a=Click Install to begin the installation process.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: checkablealone

[Files]
; ---- Головний файл та іконка ----
Source: "{#BuildDir}\{#MyAppExeName}"; DestDir: "{app}"; Flags: ignoreversion
Source: "branding\WerkLauncher.ico"; DestDir: "{app}\branding"; Flags: ignoreversion

; ---- Qt6 runtime DLLs (без тестових та зайвих модулів) ----
Source: "{#BuildDir}\Qt6*.dll"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist; Excludes: "Qt6Test*.dll,Qt6ShaderTools*.dll,Qt6VirtualKeyboard*.dll,Qt6Lottie*.dll,Qt6Quick3D*.dll"

; ---- Інші DLLs ----
Source: "{#BuildDir}\zlib1.dll"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#BuildDir}\z.dll"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#BuildDir}\icuuc.dll"; DestDir: "{app}"; Flags: skipifsourcedoesntexist

; ---- Qt Плагіни ----
Source: "{#BuildDir}\platforms\qwindows.dll"; DestDir: "{app}\platforms"; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#BuildDir}\imageformats\*.dll"; DestDir: "{app}\imageformats"; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#BuildDir}\iconengines\*.dll"; DestDir: "{app}\iconengines"; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#BuildDir}\styles\*.dll"; DestDir: "{app}\styles"; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#BuildDir}\tls\*.dll"; DestDir: "{app}\tls"; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#BuildDir}\networkinformation\*.dll"; DestDir: "{app}\networkinformation"; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#BuildDir}\generic\*.dll"; DestDir: "{app}\generic"; Flags: ignoreversion skipifsourcedoesntexist
Source: "{#BuildDir}\qml\*"; DestDir: "{app}\qml"; Flags: ignoreversion recursesubdirs createallsubdirs skipifsourcedoesntexist
Source: "{#BuildDir}\translations\*"; DestDir: "{app}\translations"; Flags: ignoreversion recursesubdirs createallsubdirs skipifsourcedoesntexist

; ---- JAR файли ----
Source: "{#BuildDir}\jars\*.jar"; DestDir: "{app}\jars"; Flags: ignoreversion skipifsourcedoesntexist

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; IconFilename: "{app}\branding\WerkLauncher.ico"
Name: "{group}\{cm:UninstallProgram,{#MyAppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; IconFilename: "{app}\branding\WerkLauncher.ico"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall; Check: ShouldAutoLaunchAfterInstall

[Code]
function ShouldAutoLaunchAfterInstall: Boolean;
begin
  Result := (not WizardSilent) or (ExpandConstant('{param:AUTORESTART|0}') = '1');
end;
// Кольори теми WerkLauncher (Theme.qml) у форматі BGR ($BBGGRR)
const
  COLOR_BG       = $15110F; // #0F1115 - Глибокий обсидіан / темний фон
  COLOR_CARD     = $221B18; // #181B22 - Фон карток та панелей
  COLOR_INPUT    = $1B1513; // #13151B - Фон полів вводу та списків
  COLOR_ACCENT   = $00AEFF; // #FFAE00 - Фірмовий теплий бурштиновий/золотий акцент
  COLOR_TEXT     = $F6F4F4; // #F4F4F6 - Основний світлий текст
  COLOR_MUTED    = $AFA39C; // #9CA3AF - Вторинний приглушений текст
  COLOR_DARK_TEXT= $80726B; // #6B7280 - Темніший допоміжний текст

function DwmSetWindowAttribute(hwnd: HWND; dwAttribute: DWORD; var pvAttribute: DWORD; cbAttribute: DWORD): Longint;
  external 'DwmSetWindowAttribute@dwmapi.dll stdcall';

function SetWindowTheme(hwnd: HWND; pszSubAppName, pszSubIdList: string): Longint;
  external 'SetWindowTheme@uxtheme.dll stdcall';

procedure StyleDarkMemo(Memo: TRichEditViewer);
var
  SavedText: String;
begin
  SavedText := Memo.Lines.Text;
  Memo.UseRichEdit := False;
  Memo.Color := COLOR_INPUT;
  Memo.Font.Name := 'Segoe UI';
  Memo.Font.Color := COLOR_TEXT;
  if SavedText <> '' then
    Memo.Lines.Text := SavedText;
end;

procedure InitializeWizard;
var
  DarkMode: DWORD;
  CaptionColor: DWORD;
  TitleTextColor: DWORD;
begin
  // Темна рамка та колір верхнього Windows 11 тітл-бара під шапку (#181B22)
  DarkMode := 1;
  DwmSetWindowAttribute(WizardForm.Handle, 20, DarkMode, SizeOf(DarkMode));
  CaptionColor := COLOR_CARD;
  DwmSetWindowAttribute(WizardForm.Handle, 35, CaptionColor, SizeOf(CaptionColor));
  TitleTextColor := COLOR_TEXT;
  DwmSetWindowAttribute(WizardForm.Handle, 36, TitleTextColor, SizeOf(TitleTextColor));

  // Налаштування базових шрифтів та форми
  WizardForm.Font.Name := 'Segoe UI';
  WizardForm.Font.Size := 9;
  WizardForm.Color := COLOR_BG;
  WizardForm.Font.Color := COLOR_TEXT;

  // Вимкнення застарілих 3D-рамок (bevels) для чистого плоского стилю
  WizardForm.Bevel.Visible := False;
  WizardForm.BeveledLabel.Visible := False;

  // Фони сторінок
  WizardForm.MainPanel.Color := COLOR_CARD;
  WizardForm.InnerPage.Color := COLOR_BG;
  WizardForm.WelcomePage.Color := COLOR_BG;
  WizardForm.FinishedPage.Color := COLOR_BG;
  WizardForm.LicensePage.Color := COLOR_BG;
  WizardForm.SelectDirPage.Color := COLOR_BG;
  WizardForm.SelectProgramGroupPage.Color := COLOR_BG;
  WizardForm.SelectTasksPage.Color := COLOR_BG;
  WizardForm.ReadyPage.Color := COLOR_BG;
  WizardForm.PreparingPage.Color := COLOR_BG;
  WizardForm.InstallingPage.Color := COLOR_BG;

  // Верхня панель (шапка)
  WizardForm.PageNameLabel.Font.Name := 'Segoe UI';
  WizardForm.PageNameLabel.Font.Style := [fsBold];
  WizardForm.PageNameLabel.Font.Color := COLOR_TEXT;
  WizardForm.PageDescriptionLabel.Font.Name := 'Segoe UI';
  WizardForm.PageDescriptionLabel.Font.Color := COLOR_MUTED;

  // Головні вітальні та фінальні заголовки (з фірмовим акцентом)
  WizardForm.WelcomeLabel1.Font.Name := 'Segoe UI';
  WizardForm.WelcomeLabel1.Font.Style := [fsBold];
  WizardForm.WelcomeLabel1.Font.Size := 14;
  WizardForm.WelcomeLabel1.Font.Color := COLOR_ACCENT;

  WizardForm.WelcomeLabel2.Font.Name := 'Segoe UI';
  WizardForm.WelcomeLabel2.Font.Color := COLOR_TEXT;

  WizardForm.FinishedHeadingLabel.Font.Name := 'Segoe UI';
  WizardForm.FinishedHeadingLabel.Font.Style := [fsBold];
  WizardForm.FinishedHeadingLabel.Font.Size := 14;
  WizardForm.FinishedHeadingLabel.Font.Color := COLOR_ACCENT;

  WizardForm.FinishedLabel.Font.Name := 'Segoe UI';
  WizardForm.FinishedLabel.Font.Color := COLOR_TEXT;

  // Текстові мітки на сторінках вибору теки, завдань та готовності
  WizardForm.SelectDirLabel.Font.Name := 'Segoe UI';
  WizardForm.SelectDirLabel.Font.Color := COLOR_TEXT;
  WizardForm.SelectDirBrowseLabel.Font.Name := 'Segoe UI';
  WizardForm.SelectDirBrowseLabel.Font.Color := COLOR_MUTED;
  WizardForm.DiskSpaceLabel.Font.Name := 'Segoe UI';
  WizardForm.DiskSpaceLabel.Font.Color := COLOR_MUTED;

  WizardForm.SelectStartMenuFolderLabel.Font.Name := 'Segoe UI';
  WizardForm.SelectStartMenuFolderLabel.Font.Color := COLOR_TEXT;
  WizardForm.SelectStartMenuFolderBrowseLabel.Font.Name := 'Segoe UI';
  WizardForm.SelectStartMenuFolderBrowseLabel.Font.Color := COLOR_MUTED;

  WizardForm.SelectTasksLabel.Font.Name := 'Segoe UI';
  WizardForm.SelectTasksLabel.Font.Color := COLOR_TEXT;

  WizardForm.ReadyLabel.Font.Name := 'Segoe UI';
  WizardForm.ReadyLabel.Font.Color := COLOR_TEXT;

  WizardForm.StatusLabel.Font.Name := 'Segoe UI';
  WizardForm.StatusLabel.Font.Color := COLOR_TEXT;
  WizardForm.FilenameLabel.Font.Name := 'Segoe UI';
  WizardForm.FilenameLabel.Font.Color := COLOR_ACCENT;

  // Поля вводу шляху (DirEdit, GroupEdit)
  WizardForm.DirEdit.Color := COLOR_INPUT;
  WizardForm.DirEdit.Font.Name := 'Segoe UI';
  WizardForm.DirEdit.Font.Color := COLOR_TEXT;

  WizardForm.GroupEdit.Color := COLOR_INPUT;
  WizardForm.GroupEdit.Font.Name := 'Segoe UI';
  WizardForm.GroupEdit.Font.Color := COLOR_TEXT;

  // Текстові поля (Ліцензія та Підсумок)
  StyleDarkMemo(WizardForm.LicenseMemo);

  WizardForm.ReadyMemo.Color := COLOR_INPUT;
  WizardForm.ReadyMemo.Font.Name := 'Segoe UI';
  WizardForm.ReadyMemo.Font.Color := COLOR_TEXT;

  WizardForm.PreparingMemo.Color := COLOR_INPUT;
  WizardForm.PreparingMemo.Font.Name := 'Segoe UI';
  WizardForm.PreparingMemo.Font.Color := COLOR_TEXT;

  // Радіокнопки ліцензії
  SetWindowTheme(WizardForm.LicenseAcceptedRadio.Handle, '', '');
  WizardForm.LicenseAcceptedRadio.Font.Name := 'Segoe UI';
  WizardForm.LicenseAcceptedRadio.Font.Color := COLOR_TEXT;
  SetWindowTheme(WizardForm.LicenseNotAcceptedRadio.Handle, '', '');
  WizardForm.LicenseNotAcceptedRadio.Font.Name := 'Segoe UI';
  WizardForm.LicenseNotAcceptedRadio.Font.Color := COLOR_MUTED;

  // Радіокнопки підготовки
  SetWindowTheme(WizardForm.PreparingYesRadio.Handle, '', '');
  WizardForm.PreparingYesRadio.Font.Name := 'Segoe UI';
  WizardForm.PreparingYesRadio.Font.Color := COLOR_TEXT;
  SetWindowTheme(WizardForm.PreparingNoRadio.Handle, '', '');
  WizardForm.PreparingNoRadio.Font.Name := 'Segoe UI';
  WizardForm.PreparingNoRadio.Font.Color := COLOR_MUTED;

  // Список завдань (іконок)
  WizardForm.TasksList.Color := COLOR_INPUT;
  WizardForm.TasksList.Font.Name := 'Segoe UI';
  WizardForm.TasksList.Font.Color := COLOR_TEXT;
end;
