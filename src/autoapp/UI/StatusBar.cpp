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
                , titledClock_(new QLabel(this))
                , titledTemp_(new QLabel(QStringLiteral("--°"), this))
                , homeLogoButton_(new QPushButton(this))
                , homeLogo_(new MercedesLogo(homeLogoButton_, UiConstants::STATUS_BACK_ICON_SIZE))
                , homeTitleLabel_(new QLabel(this))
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

                // Home layout: Mercedes logo button (left)
                homeLogoButton_->setObjectName(QStringLiteral("statusHomeLogoButton"));
                const int logoSize = UiConstants::STATUS_BACK_ICON_SIZE;
                homeLogoButton_->setFixedSize(logoSize, logoSize);
                homeLogoButton_->setFlat(true);
                homeLogoButton_->setFocusPolicy(Qt::NoFocus);
                homeLogoButton_->setCursor(Qt::PointingHandCursor);
                homeLogoButton_->setStyleSheet(QStringLiteral("background:transparent;border:none;"));
                homeLogo_->setAttribute(Qt::WA_TransparentForMouseEvents, true);
                homeLogo_->setColor(QColor(0xC8, 0xC8, 0xCC));
                homeLogo_->move(0, 0);
                connect(homeLogoButton_, &QPushButton::pressed, this, &StatusBar::homeLogoClicked);

                // "MERCEDES SYSTEM" text next to logo (same style as titled pages: uppercase, Inter DemiBold)
                homeTitleLabel_->setObjectName(QStringLiteral("statusHomeTitle"));
                QFont homeTitleFont(QStringLiteral("Inter"));
                homeTitleFont.setPixelSize(UiConstants::STATUS_TITLE_FONT_SIZE);
                homeTitleFont.setWeight(QFont::DemiBold);
                homeTitleFont.setLetterSpacing(QFont::PercentageSpacing, UiConstants::QUADRANT_LABEL_SPACING_PCT);
                homeTitleLabel_->setFont(homeTitleFont);
                homeTitleLabel_->setText(QStringLiteral("MERCEDES SYSTEM").toUpper());

                // Titled layout: back button
                backButton_->setObjectName(QStringLiteral("statusBackButton"));
                backButton_->setFixedSize(logoSize, logoSize);
                backButton_->setFlat(true);
                backButton_->setFocusPolicy(Qt::NoFocus);
                backButton_->setCursor(Qt::PointingHandCursor);
                backButton_->setStyleSheet(QStringLiteral("background:transparent;border:none;"));
                backLogo_->setAttribute(Qt::WA_TransparentForMouseEvents, true);
                backLogo_->setColor(QColor(0xC8, 0xC8, 0xCC));
                backLogo_->move(0, 0);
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
                // Home layout: Mercedes logo | "MERCEDES SYSTEM" | stretch | temp | clock
                // (matches titled layout order: temp left, clock right)
                homeLayout_->setContentsMargins(UiConstants::STATUS_BAR_MARGIN, 6, UiConstants::STATUS_BAR_MARGIN, 0);
                homeLayout_->setSpacing(8);

                homeLayout_->addWidget(homeLogoButton_, 0, Qt::AlignVCenter);
                homeLayout_->addSpacing(8);
                homeLayout_->addWidget(homeTitleLabel_, 0, Qt::AlignVCenter);
                homeLayout_->addStretch();
                homeLayout_->addWidget(homeTemp_, 0, Qt::AlignVCenter);
                homeLayout_->addWidget(homeClock_, 0, Qt::AlignVCenter);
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
                homeLogoButton_->show();
                homeTitleLabel_->show();
                homeLogo_->show();
            }

            void StatusBar::showTitledLayout()
            {
                stack_->setCurrentIndex(1);
                backButton_->show();
                titleLabel_->show();
                homeLogoButton_->hide();
                homeTitleLabel_->hide();
                homeLogo_->hide();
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
