#pragma once

#include <QSize>
#include <QWidget>

class QQuickWidget;

namespace GuiUtil
{
QQuickWidget *createQuickWidget(QWidget *parent = nullptr);
QString uploadPaste(const QString &text, QWidget *parentWidget);
void setClipboardText(const QString &text);
void fitWindowToAvailableScreen(QWidget *window, const QSize &preferredSize);
QStringList BrowseForFiles(QString context, QString caption, QString filter, QString defaultPath, QWidget *parentWidget);
QString BrowseForFile(QString context, QString caption, QString filter, QString defaultPath, QWidget *parentWidget);
}
