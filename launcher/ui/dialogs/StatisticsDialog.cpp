#include "StatisticsDialog.h"

#include <QDateTime>
#include <QFrame>
#include <QHBoxLayout>
#include <QProgressBar>
#include <QScrollArea>
#include <algorithm>
#include <vector>

#include "Application.h"
#include "BaseInstance.h"
#include "InstanceList.h"
#include "MMCTime.h"
#include "icons/IconList.h"
#include "ui/widgets/CustomTitleBar.h"

StatisticsDialog::StatisticsDialog(QWidget *parent) : QDialog(parent) {
    setWindowTitle(tr("Playtime Statistics"));
    setMinimumSize(480, 420);
    resize(540, 480);
    setWindowFlags(Qt::FramelessWindowHint | windowFlags());

    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);

    auto *titleBar = new CustomTitleBar(this);
    titleBar->setTitle(tr("Playtime Statistics"));
    m_layout->addWidget(titleBar);

    auto *contentWidget = new QWidget(this);
    contentWidget->setStyleSheet("background-color: #0f1115;");
    auto *contentLayout = new QVBoxLayout(contentWidget);
    contentLayout->setContentsMargins(18, 16, 18, 18);
    contentLayout->setSpacing(14);
    m_layout->addWidget(contentWidget, 1);

    // Hero total playtime card
    auto *heroCard = new QFrame(contentWidget);
    heroCard->setStyleSheet(
        "QFrame { background-color: #171b24; border: 1px solid #252a36; border-radius: 12px; }");
    auto *heroLayout = new QVBoxLayout(heroCard);
    heroLayout->setContentsMargins(18, 16, 18, 16);
    heroLayout->setSpacing(4);

    auto *heroCaption = new QLabel(tr("Total Playtime"), heroCard);
    heroCaption->setStyleSheet(
        "color: #9ca3af; font-family: 'Inter'; font-size: 12px; border: none; background: transparent;");
    heroLayout->addWidget(heroCaption, 0, Qt::AlignCenter);

    m_totalTimeLabel = new QLabel(heroCard);
    m_totalTimeLabel->setStyleSheet(
        "color: #f59e0b; font-family: 'Unbounded', 'Inter'; font-size: 24px; font-weight: 700; border: none; background: transparent;");
    m_totalTimeLabel->setAlignment(Qt::AlignCenter);
    heroLayout->addWidget(m_totalTimeLabel, 0, Qt::AlignCenter);

    contentLayout->addWidget(heroCard);

    // Scrollable modern list of instances
    auto *scrollArea = new QScrollArea(contentWidget);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setStyleSheet("QScrollArea { background: transparent; border: none; }");

    auto *listContainer = new QWidget();
    listContainer->setStyleSheet("background: transparent;");
    auto *listLayout = new QVBoxLayout(listContainer);
    listLayout->setContentsMargins(0, 0, 6, 0);
    listLayout->setSpacing(8);
    scrollArea->setWidget(listContainer);
    contentLayout->addWidget(scrollArea, 1);

    int totalTimePlayed = APPLICATION->instances()->getTotalPlayTime();
    QString totalTimeStr =
        totalTimePlayed > 0 ? Time::prettifyDuration(totalTimePlayed) : tr("0s");
    m_totalTimeLabel->setText(totalTimeStr);

    struct StatRow {
        QString name;
        QString iconKey;
        int64_t timePlayed;
    };
    std::vector<StatRow> rows;
    int count = APPLICATION->instances()->count();
    int64_t maxTime = 1;
    for (int i = 0; i < count; ++i) {
        auto inst = APPLICATION->instances()->at(i);
        if (!inst)
            continue;
        int64_t tp = inst->totalTimePlayed();
        if (tp <= 0)
            continue;
        rows.push_back({inst->name(), inst->iconKey(), tp});
        maxTime = std::max(maxTime, tp);
    }

    std::sort(rows.begin(), rows.end(), [](const StatRow &a, const StatRow &b) {
        return a.timePlayed > b.timePlayed;
    });

    if (rows.empty()) {
        auto *emptyLbl = new QLabel(tr("No playtime recorded yet."), listContainer);
        emptyLbl->setAlignment(Qt::AlignCenter);
        emptyLbl->setStyleSheet("color: #6b7280; font-size: 13px; padding: 32px;");
        listLayout->addWidget(emptyLbl);
    } else {
        for (const auto &r : rows) {
            auto *card = new QFrame(listContainer);
            card->setStyleSheet(
                "QFrame { background-color: #171b24; border: 1px solid #252a36; border-radius: 10px; }");
            auto *cardLayout = new QHBoxLayout(card);
            cardLayout->setContentsMargins(12, 10, 14, 10);
            cardLayout->setSpacing(12);

            auto *iconLbl = new QLabel(card);
            iconLbl->setFixedSize(34, 34);
            iconLbl->setStyleSheet("border: none; background: transparent;");
            iconLbl->setPixmap(APPLICATION->icons()->getIcon(r.iconKey).pixmap(32, 32));
            iconLbl->setScaledContents(true);
            cardLayout->addWidget(iconLbl);

            auto *midCol = new QVBoxLayout();
            midCol->setSpacing(5);

            auto *topRow = new QHBoxLayout();
            auto *nameLbl = new QLabel(r.name, card);
            nameLbl->setStyleSheet(
                "color: #f3f4f6; font-family: 'Inter'; font-size: 13px; font-weight: 600; border: none; background: transparent;");
            auto *timeLbl = new QLabel(Time::prettifyDuration(r.timePlayed), card);
            timeLbl->setStyleSheet(
                "color: #9ca3af; font-family: 'Inter'; font-size: 12px; font-weight: 500; border: none; background: transparent;");
            topRow->addWidget(nameLbl, 1);
            topRow->addWidget(timeLbl);
            midCol->addLayout(topRow);

            auto *bar = new QProgressBar(card);
            bar->setTextVisible(false);
            bar->setFixedHeight(6);
            bar->setRange(0, 1000);
            bar->setValue(static_cast<int>((static_cast<double>(r.timePlayed) / maxTime) * 1000.0));
            bar->setStyleSheet(
                "QProgressBar { background-color: #252a36; border: none; border-radius: 3px; }"
                "QProgressBar::chunk { background-color: #f59e0b; border-radius: 3px; }");
            midCol->addWidget(bar);

            cardLayout->addLayout(midCol, 1);
            listLayout->addWidget(card);
        }
    }
    listLayout->addStretch();

    m_table = nullptr;
    m_closeButton = nullptr;
}

StatisticsDialog::~StatisticsDialog() {}

void StatisticsDialog::populate() {}
