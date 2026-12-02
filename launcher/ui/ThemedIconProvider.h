#pragma once

#include <QQuickImageProvider>
#include <QIcon>
#include <QPixmap>
#include "Application.h"
#include "icons/IconList.h"

class ThemedIconProvider : public QQuickImageProvider {
public:
    ThemedIconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}

    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override {
        QString cleanId = id;
        int queryIndex = cleanId.indexOf('?');
        if (queryIndex != -1) {
            cleanId = cleanId.left(queryIndex);
        }

        QIcon icon = APPLICATION->getThemedIcon(cleanId);
        if (icon.isNull()) {
            icon = APPLICATION->icons()->getIcon(cleanId);
        }
        if (icon.isNull()) {
            return QPixmap();
        }
        QSize actualSize = requestedSize.isValid() ? requestedSize : QSize(64, 64);
        actualSize.setWidth(qBound(24, actualSize.width(), 512));
        actualSize.setHeight(qBound(24, actualSize.height(), 512));
        if (size) {
            *size = actualSize;
        }
        return icon.pixmap(actualSize);
    }
};
