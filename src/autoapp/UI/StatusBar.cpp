/*
 *  This file is part of openauto project.
 *  (UI head-unit status band: unified bar implementation. See header.)
 */

#include <f1x/openauto/autoapp/UI/MercedesLogo.hpp>
#include <f1x/openauto/autoapp/UI/StatusBar.hpp>
#include <f1x/openauto/autoapp/UI/UiConstants.hpp>
#include <QHBoxLayout>
#include <QPainter>
#include <QPushButton>
#include <QStackedWidget>
#include <QTime>

namespace f1x
{
namespace openauto
{
    namespace autoapp
    {
        namespace ui
        {

            StatusBar::StatusBar(QWidget* parent)
                : QWidget(parent)
                , stack_(new QStackedWidget(this))
                , homeContainer_(new QWidget(stack_))
                , homeLayout_(new QHBoxLayout(homeContainer_))
                , titledContainer_(new QWidget(stack_))
                , titledLayout_(new QHBoxLayout(titledContainer_))
                , homeClock_(new QLabel(this))
                , homeTemp_(new QLabel(QStringLiteral("--°"), this))
                , labelSignal_(new QLabel(QStringLiteral("NO SIG"), this))
                , titledClock_(new QLabel(this))
                , titledTemp_(new QLabel(QStringLiteral("--°"), this))
                , backButton_(new QPushButton(this))
                , backLogo_(new MercedesLogo(backButton_, UiConstants::STATUS_BACK_ICON_SIZE))
                , titleLabel_(new QLabel(this))
                , timer_(new QTimer(this))
                , night_(false)
            {
                setFocusPolicy(Qt::NoFocus);
                setFixedHeight(UiConstants::STATUS_BAR_HEIGHT);

                homeClock_->setObjectName(QStringLiteral("labelClock"));
                homeTemp_->setObjectName(QStringLiteral("labelTemp"));
                titledClock_->setObjectName(QStringLiteral("labelClock"));
                titledTemp_->setObjectName(QStringLiteral("labelTemp"));
                labelSignal_->setObjectName(QStringLiteral("labelSignal"));

                backButton_->setObjectName(QStringLiteral("statusBackButton"));
                // Logo only, no background/border — sized to match text height (~24px)
                // to blend with clock/temp (§42).
                const int logoSize = UiConstants::STATUS_BACK_ICON_SIZE;
                backButton_->setFixedSize(logoSize, logoSize);
                backButton_->setFlat(true);
                backButton_->setFocusPolicy(Qt::NoFocus);
                backButton_->setCursor(Qt::PointingHandCursor);
                backButton_->setStyleSheet(QStringLiteral("background:transparent;border:none;"));
                backLogo_->setAttribute(Qt::WA_TransparentForMouseEvents, true);
                backLogo_->setColor(QColor(0xC8, 0xC8, 0xCC));
                backLogo_->move(0, 0);
                // Touch-first (§40): navigate on PRESS, not clicked.
                // No active state change for status bar logo (unlike central logo):
                // changing active state triggers repaint which conflicts with
                // race page fade animation (StackAll + opacity effect).
                connect(backButton_, &QPushButton::pressed, this, &StatusBar::backClicked);

                titleLabel_->setObjectName(QStringLiteral("statusTitle"));
                QFont titleFont(QStringLiteral("Inter"));
                titleFont.setPixelSize(UiConstants::STATUS_TITLE_FONT_SIZE);
                titleFont.setWeight(QFont::DemiBold);
                titleFont.setLetterSpacing(QFont::PercentageSpacing, UiConstants::QUADRANT_LABEL_SPACING_PCT);
                titleLabel_->setFont(titleFont);

                // Build both layouts once at startup
                buildHomeLayout();
                buildTitledLayout();

                // Stacked widget setup
                stack_->addWidget(homeContainer_);
                stack_->addWidget(titledContainer_);
                stack_->setCurrentIndex(0);

                // Main layout for StatusBar
                auto* mainLayout = new QHBoxLayout(this);
                mainLayout->setContentsMargins(0, 0, 0, 0);
                mainLayout->addWidget(stack_);

                connect(timer_, &QTimer::timeout, this, &StatusBar::updateClock);
                timer_->start(1000);
                this->updateClock();
            }

            void StatusBar::buildHomeLayout()
            {
                // Home layout: backButton | clock | temp | stretch | signal
                // Note: backButton is hidden by default, shown when titled
                homeLayout_->setContentsMargins(UiConstants::STATUS_BAR_MARGIN, 6, UiConstants::STATUS_BAR_MARGIN, 0);
                homeLayout_->setSpacing(8);

                // Placeholder for backButton (hidden in home)
                homeLayout_->addWidget(backButton_, 0, Qt::AlignVCenter);
                homeLayout_->addSpacing(10);
                homeLayout_->addWidget(homeClock_, 0, Qt::AlignVCenter);
                homeLayout_->addWidget(homeTemp_, 0, Qt::AlignVCenter);
                homeLayout_->addStretch();
                homeLayout_->addWidget(labelSignal_, 0, Qt::AlignVCenter);
            }

            void StatusBar::buildTitledLayout()
            {
                // Titled layout: backButton | title | stretch | temp | clock
                titledLayout_->setContentsMargins(UiConstants::STATUS_BAR_MARGIN, 6, UiConstants::STATUS_BAR_MARGIN, 0);
                titledLayout_->setSpacing(8);

                titledLayout_->addWidget(backButton_, 0, Qt::AlignVCenter);
                titledLayout_->addSpacing(10);
                titledLayout_->addWidget(titleLabel_, 0, Qt::AlignVCenter);
                titledLayout_->addStretch();
                titledLayout_->addWidget(titledTemp_, 0, Qt::AlignVCenter);
                titledLayout_->addWidget(titledClock_, 0, Qt::AlignVCenter);
            }

            void StatusBar::showHomeLayout()
            {
                stack_->setCurrentIndex(0);
                backButton_->hide();
                titleLabel_->hide();
                labelSignal_->show();
            }

            void StatusBar::showTitledLayout()
            {
                stack_->setCurrentIndex(1);
                backButton_->show();
                titleLabel_->show();
                labelSignal_->hide();
            }

            void StatusBar::setNightMode(bool on)
            {
                if (night_ != on)
                {
                    night_ = on;
                    this->update();
                }
            }

            void StatusBar::setTemp(int tempC)
            {
                const QString text = QString::number(tempC) + QStringLiteral("°");
                homeTemp_->setText(text);
                titledTemp_->setText(text);
            }

            void StatusBar::setTempPlaceholder()
            {
                homeTemp_->setText(QStringLiteral("--°"));
                titledTemp_->setText(QStringLiteral("--°"));
            }

            void StatusBar::setTitle(const QString& title)
            {
                // Empty title = home layout; non-empty = titled page layout.
                const bool titled = !title.isEmpty();
                if (titled)
                {
                    titleLabel_->setText(title.toUpper());
                }
                if (titled)
                {
                    showTitledLayout();
                }
                else
                {
                    showHomeLayout();
                }
            }

            void StatusBar::paintEvent(QPaintEvent*)
            {
                QPainter painter(this);
                painter.fillRect(rect(), night_ ? QColor(0, 0, 0) : QColor(13, 13, 15));
            }

            void StatusBar::updateClock()
            {
                const QString time = QTime::currentTime().toString(QStringLiteral("HH:mm"));
                homeClock_->setText(time);
                titledClock_->setText(time);
            }

        } // namespace ui
    } // namespace autoapp
} // namespace openauto
} // namespace f1x
