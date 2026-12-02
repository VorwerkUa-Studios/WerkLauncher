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

#include "NewInstanceDialog.h"
#include "Application.h"
#include "ui/widgets/CustomTitleBar.h"
#include "ui_NewInstanceDialog.h"
#include <BaseVersion.h>
#include <InstanceList.h>
#include <icons/IconList.h>
#include <tasks/Task.h>

#include "IconPickerDialog.h"
#include "DesktopServices.h"
#include "icons/IconUtils.h"
#include "ProgressDialog.h"
#include "VersionSelectDialog.h"

#include <QCompleter>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFrame>
#include <QLayout>
#include <QHBoxLayout>
#include <QListWidget>
#include <QSizeGrip>
#include <QPushButton>
#include <QValidator>

#include "ui/pages/modplatform/ImportPage.h"
#include "ui/pages/modplatform/VanillaPage.h"
#include "ui/pages/modplatform/modrinth/ModrinthPage.h"
#include "ui/pages/modplatform/werk/WerkModpacksPage.h"
#include "ui/pages/modplatform/curseforge/CurseForgePage.h"
#include "ui/widgets/PageContainer.h"
#include "ui/GuiUtil.h"

NewInstanceDialog::NewInstanceDialog(const QString &initialGroup,
                                     const QString &url, QWidget *parent)
    : QDialog(parent), ui(new Ui::NewInstanceDialog) {
  setWindowFlags(Qt::FramelessWindowHint | windowFlags());
  ui->setupUi(this);

  auto titleBar = new CustomTitleBar(this);
  titleBar->setTitle(tr("New Instance"));
  ui->verticalLayout->insertWidget(0, titleBar);
  ui->verticalLayout->setContentsMargins(0, 0, 0, 0);
  ui->verticalLayout->setSpacing(0);
  // Increase spacing between icon, labels, and tabs
  ui->gridLayout_2->setContentsMargins(12, 10, 12, 10);
  ui->gridLayout_2->setColumnMinimumWidth(1, 20);
  ui->gridLayout_2->setHorizontalSpacing(15);
  // Add some margin to the original top layout content if needed,
  // but usually we want the whole dialog to be tight.
  // Actually, ui_NewInstanceDialog.h might have margins on the horizontal
  // layouts inside.

  setWindowIcon(APPLICATION->getThemedIcon("new"));

  InstIconKey = "default";
  ui->iconButton->setIcon(APPLICATION->icons()->getIcon(InstIconKey));

  auto groupList = APPLICATION->instances()->getGroups();
  groupList.removeDuplicates();
  groupList.sort(Qt::CaseInsensitive);
  groupList.removeOne("");
  if (!initialGroup.isEmpty() && !groupList.contains(initialGroup)) {
    groupList.push_front(initialGroup);
  }
  groupList.push_front("");

  ui->groupBox->addItems(groupList);
  int index = groupList.indexOf(initialGroup);
  if (index == -1) {
    index = 0;
  }
  ui->groupBox->setCurrentIndex(index);
  ui->groupBox->lineEdit()->setPlaceholderText(tr("Select or type a group..."));

  QCompleter *completer = new QCompleter(groupList, this);
  completer->setCaseSensitivity(Qt::CaseInsensitive);
  completer->setCompletionMode(QCompleter::PopupCompletion);
  ui->groupBox->setCompleter(completer);

  // NOTE: m_buttons must be initialized before PageContainer, because it
  // indirectly accesses m_buttons through setSuggestedPack! Do not move this
  // below.
  m_buttons = new QDialogButtonBox(
      QDialogButtonBox::Help | QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

  m_container = new PageContainer(this);
  m_container->setSizePolicy(QSizePolicy::Policy::Preferred,
                             QSizePolicy::Policy::Expanding);
  m_container->layout()->setContentsMargins(0, 6, 0, 0);
  ui->verticalLayout->insertWidget(2, m_container);

  auto buttonsLayout = new QHBoxLayout();
  buttonsLayout->setContentsMargins(0, 0, 0, 0);
  buttonsLayout->addWidget(m_buttons);
  auto sizeGrip = new QSizeGrip(this);
  buttonsLayout->addWidget(sizeGrip, 0, Qt::AlignBottom | Qt::AlignRight);
  m_container->addButtons(buttonsLayout);

  // Bonk Qt over its stupid head and make sure it understands which button is
  // the default one... See:
  // https://stackoverflow.com/questions/24556831/qbuttonbox-set-default-button
  auto OkButton = m_buttons->button(QDialogButtonBox::Ok);
  OkButton->setDefault(true);
  OkButton->setAutoDefault(true);
  connect(OkButton, &QPushButton::clicked, this, &NewInstanceDialog::accept);

  auto CancelButton = m_buttons->button(QDialogButtonBox::Cancel);
  CancelButton->setDefault(false);
  CancelButton->setAutoDefault(false);
  connect(CancelButton, &QPushButton::clicked, this,
          &NewInstanceDialog::reject);

  auto HelpButton = m_buttons->button(QDialogButtonBox::Help);
  HelpButton->setDefault(false);
  HelpButton->setAutoDefault(false);
  connect(HelpButton, &QPushButton::clicked, m_container, &PageContainer::help);

  if (!url.isEmpty()) {
    QUrl actualUrl(url);
    m_container->selectPage("import");
    importPage->setUrl(url);
  }

  connect(APPLICATION, &QApplication::focusChanged, this,
          &NewInstanceDialog::onFocusChanged);

  updateDialogState();

  GuiUtil::fitWindowToAvailableScreen(this, QSize(900, 650));
}

void NewInstanceDialog::reject() {

  QDialog::reject();
}

void NewInstanceDialog::accept() {
  importIconNow();
  QDialog::accept();
}

QList<BasePage *> NewInstanceDialog::getPages() {
  importPage = new ImportPage(this);
  return {new VanillaPage(this),
          importPage,
          new CurseForgePage(this),
          new ModrinthPage(this),
          new WerkModpacksPage(this)};
}

QString NewInstanceDialog::dialogTitle() { return tr("New Instance"); }

NewInstanceDialog::~NewInstanceDialog() { delete ui; }

void NewInstanceDialog::setSuggestedPack(const QString &name,
                                         InstanceTask *task) {
  creationTask.reset(task);

  defaultInstName = name;
  ui->instNameTextBox->setPlaceholderText(name);

  if (!instNameChanged) {
    ui->instNameTextBox->setText(name);
  }

  if (!task) {
    ui->iconButton->setIcon(APPLICATION->icons()->getIcon("default"));
    importIcon = false;
  }

  auto allowOK = task && !instName().isEmpty();
  m_buttons->button(QDialogButtonBox::Ok)->setEnabled(allowOK);
}

void NewInstanceDialog::setSuggestedIconFromFile(const QString &path,
                                                 const QString &name) {
  importIcon = true;
  importIconPath = path;
  importIconName = name;

  // Hmm, for some reason they can be to small
  ui->iconButton->setIcon(QIcon(path));
}

void NewInstanceDialog::setSuggestedIcon(const QString &key) {
  auto icon = APPLICATION->icons()->getIcon(key);
  importIcon = false;

  ui->iconButton->setIcon(icon);
}

InstanceTask *NewInstanceDialog::extractTask() {
  InstanceTask *extracted = creationTask.get();
  creationTask.release();
  extracted->setName(instName());
  extracted->setGroup(instGroup());
  extracted->setIcon(iconKey());
  return extracted;
}

void NewInstanceDialog::updateDialogState() {
  auto allowOK = creationTask && !instName().isEmpty();
  auto OkButton = m_buttons->button(QDialogButtonBox::Ok);
  if (OkButton->isEnabled() != allowOK) {
    OkButton->setEnabled(allowOK);
  }
}

QString NewInstanceDialog::instName() const {
  auto result = ui->instNameTextBox->text().trimmed();
  if (result.size()) {
    return result;
  }
  result = ui->instNameTextBox->placeholderText().trimmed();
  if (result.size()) {
    return result;
  }
  return QString();
}

QString NewInstanceDialog::instGroup() const {
  return ui->groupBox->currentText();
}
QString NewInstanceDialog::iconKey() const { return InstIconKey; }

void NewInstanceDialog::on_iconButton_clicked() {
  importIconNow(); // so the user can switch back

  auto *popup = new QFrame(this, Qt::Popup | Qt::FramelessWindowHint);
  popup->setAttribute(Qt::WA_DeleteOnClose);
  popup->setStyleSheet(QStringLiteral(
      "QFrame { background-color: #1c2029; border: 1px solid #323744; border-radius: 10px; }"
      "QListWidget { background-color: #13151b; border: 1px solid #2a2e39; border-radius: 8px; padding: 6px; outline: none; }"
      "QListWidget::item { border-radius: 6px; padding: 4px; }"
      "QListWidget::item:selected { background-color: rgba(255, 174, 0, 0.25); border: 1px solid #ffae00; }"
      "QListWidget::item:hover { background-color: rgba(255, 255, 255, 0.08); }"));

  auto *layout = new QVBoxLayout(popup);
  layout->setContentsMargins(10, 10, 10, 10);
  layout->setSpacing(8);

  auto *listWidget = new QListWidget(popup);
  listWidget->setViewMode(QListView::IconMode);
  listWidget->setResizeMode(QListView::Adjust);
  listWidget->setMovement(QListView::Static);
  listWidget->setWrapping(true);
  listWidget->setIconSize(QSize(36, 36));
  listWidget->setGridSize(QSize(52, 52));
  listWidget->setSpacing(4);
  listWidget->setMinimumSize(320, 220);

  auto populateIcons = [this, listWidget]() {
    listWidget->clear();
    auto icons = APPLICATION->icons();
    if (!icons) {
      return;
    }
    for (int i = 0; i < icons->rowCount(); ++i) {
      const QString key = icons->data(icons->index(i, 0), Qt::UserRole).toString();
      if (key.isEmpty()) {
        continue;
      }
      auto *item = new QListWidgetItem(icons->getIcon(key), QString(), listWidget);
      item->setData(Qt::UserRole, key);
      item->setToolTip(key);
      if (key == InstIconKey) {
        listWidget->setCurrentItem(item);
      }
    }
  };
  populateIcons();

  connect(listWidget, &QListWidget::itemClicked, this,
          [this, popup](QListWidgetItem *item) {
            if (!item) {
              return;
            }
            const QString key = item->data(Qt::UserRole).toString();
            if (!key.isEmpty()) {
              InstIconKey = key;
              ui->iconButton->setIcon(APPLICATION->icons()->getIcon(InstIconKey));
              importIcon = false;
            }
            popup->close();
          });

  layout->addWidget(listWidget);

  auto *btnLayout = new QHBoxLayout();
  btnLayout->setSpacing(6);
  auto *addBtn = new QPushButton(tr("Add Icon"), popup);
  auto *folderBtn = new QPushButton(tr("Open Folder"), popup);
  btnLayout->addWidget(addBtn);
  btnLayout->addWidget(folderBtn);
  btnLayout->addStretch();
  layout->addLayout(btnLayout);

  connect(addBtn, &QPushButton::clicked, this, [this, popup, populateIcons]() {
    auto filter = IconUtils::getIconFilter();
    QStringList fileNames = QFileDialog::getOpenFileNames(
        this, tr("Select Icons"), QString(), tr("Icons %1").arg(filter));
    if (!fileNames.isEmpty()) {
      APPLICATION->icons()->installIcons(fileNames);
      populateIcons();
    }
    popup->raise();
  });

  connect(folderBtn, &QPushButton::clicked, this, []() {
    DesktopServices::openDirectory(APPLICATION->icons()->getDirectory());
  });

  popup->adjustSize();
  const QPoint anchor = ui->iconButton->mapToGlobal(QPoint(0, ui->iconButton->height() + 4));
  popup->move(anchor);
  popup->show();
}

void NewInstanceDialog::on_resetNameButton_clicked() {
  ui->instNameTextBox->setText(defaultInstName);
  instNameChanged = false;
}

void NewInstanceDialog::on_instNameTextBox_textChanged(const QString &arg1) {
  updateDialogState();
}

void NewInstanceDialog::on_instNameTextBox_textEdited(const QString &text) {
  instNameChanged = true;
}

void NewInstanceDialog::onFocusChanged(QWidget *, QWidget *newWidget) {
  if (newWidget == ui->instNameTextBox && !instNameChanged) {
    QTimer::singleShot(0, ui->instNameTextBox, &QLineEdit::selectAll);
  }
}

void NewInstanceDialog::importIconNow() {
  if (importIcon) {
    APPLICATION->icons()->installIcon(importIconPath, importIconName);
    InstIconKey = importIconName;
    importIcon = false;
  }
  APPLICATION->settings()->set("NewInstanceGeometry",
                               saveGeometry().toBase64());
}
