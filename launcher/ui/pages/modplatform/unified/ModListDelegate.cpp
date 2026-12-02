#include "ModListDelegate.h"
#include "UnifiedModData.h"
#include <QPainter>
#include <QApplication>

namespace Unified {

ModListDelegate::ModListDelegate(QObject *parent) : QStyledItemDelegate(parent) {}

QSize ModListDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const {
    return QSize(option.rect.width(), 86);
}

void ModListDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                            const QModelIndex &index) const {
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);

    QRect rect = option.rect;

    QColor bgColor(QStringLiteral("#1e1e22"));
    QColor borderColor(QStringLiteral("#2d2d34"));

    if (option.state & QStyle::State_Selected) {
        borderColor = QColor(QStringLiteral("#ffae00"));
        bgColor = QColor(QStringLiteral("#2a2a30"));
    } else if (option.state & QStyle::State_MouseOver) {
        bgColor = QColor(QStringLiteral("#25252a"));
        borderColor = QColor(QStringLiteral("#45454e"));
    }

    painter->setBrush(bgColor);
    painter->setPen(QPen(borderColor, (option.state & QStyle::State_Selected) ? 1.5 : 1.0));

    QRect cardRect = rect.adjusted(3, 3, -3, -3);
    painter->drawRoundedRect(cardRect, 8, 8);

    // Margin inside card
    int m = 10;
    QRect contentRect = cardRect.adjusted(m, m, -m, -m);

    // Get Data
    QVariant dataVar = index.data(Qt::UserRole);
    if (!dataVar.canConvert<UnifiedModData>()) {
        painter->restore();
        return;
    }
    UnifiedModData mod = dataVar.value<UnifiedModData>();

    // Draw Icon (48x48) on the left
    int iconSize = 48;
    QRect iconRect(contentRect.x(), contentRect.y() + (contentRect.height() - iconSize) / 2, iconSize, iconSize);
    painter->setBrush(QColor(QStringLiteral("#161619")));
    painter->setPen(QPen(QColor(QStringLiteral("#33333a")), 1));
    painter->drawRoundedRect(iconRect.adjusted(-2, -2, 2, 2), 8, 8);

    QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
    if (!icon.isNull()) {
        icon.paint(painter, iconRect, Qt::AlignCenter);
    }

    // Platform badge on top-right
    QString badgeText = (mod.platform == Platform::CurseForge) ? QStringLiteral("CurseForge") : QStringLiteral("Modrinth");
    QColor badgeColor = (mod.platform == Platform::CurseForge) ? QColor(QStringLiteral("#f16436")) : QColor(QStringLiteral("#1bd96a"));
    QFont badgeFont = option.font;
    badgeFont.setPointSize(8);
    badgeFont.setBold(true);
    painter->setFont(badgeFont);
    const int badgeW = painter->fontMetrics().horizontalAdvance(badgeText) + 14;
    QRect badgeRect(contentRect.right() - badgeW, contentRect.top(), badgeW, 18);
    QColor badgeBg = badgeColor;
    badgeBg.setAlpha(36);
    painter->setBrush(badgeBg);
    painter->setPen(QPen(badgeColor, 1));
    painter->drawRoundedRect(badgeRect, 5, 5);
    painter->setPen(badgeColor);
    painter->drawText(badgeRect, Qt::AlignCenter, badgeText);

    // Texts on the right of the icon
    int textX = iconRect.right() + 12;

    // Mod Name
    QRect nameRect(textX, contentRect.top(), badgeRect.left() - textX - 8, 20);
    QFont nameFont = option.font;
    nameFont.setBold(true);
    nameFont.setPointSize(nameFont.pointSize() + 1);
    painter->setFont(nameFont);
    
    if (option.state & QStyle::State_Selected) {
        painter->setPen(option.palette.color(QPalette::Text));
    } else {
        painter->setPen(option.palette.color(QPalette::Text));
    }
    
    QString elidedName = painter->fontMetrics().elidedText(mod.name, Qt::ElideRight, nameRect.width());
    painter->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter, elidedName);

    // Author & Downloads
    QRect authorRect(textX, nameRect.bottom() + 2, contentRect.width() - textX + contentRect.left(), 16);
    QFont infoFont = option.font;
    infoFont.setPointSize(infoFont.pointSize() - 1);
    painter->setFont(infoFont);
    
    QColor grayColor = option.palette.color(QPalette::Text);
    grayColor.setAlpha(150);
    painter->setPen(grayColor);

    QString dlStr;
    if (mod.downloadCount >= 1000000) {
        dlStr = QString::number(mod.downloadCount / 1000000.0, 'f', 1) + "M DLs";
    } else if (mod.downloadCount >= 1000) {
        dlStr = QString::number(mod.downloadCount / 1000.0, 'f', 1) + "K DLs";
    } else {
        dlStr = QString::number(mod.downloadCount) + " DLs";
    }
    
    QString authorStr = QString("by %1 • %2").arg(mod.author).arg(dlStr);
    painter->drawText(authorRect, Qt::AlignLeft | Qt::AlignVCenter, authorStr);

    // Summary
    QRect summaryRect(textX, authorRect.bottom() + 2, contentRect.width() - textX + contentRect.left(), 30);
    painter->setFont(option.font); // normal font
    QString elidedSummary = painter->fontMetrics().elidedText(mod.summary, Qt::ElideRight, summaryRect.width());
    painter->drawText(summaryRect, Qt::AlignLeft | Qt::AlignTop, elidedSummary);

    painter->restore();
}

} // namespace Unified
