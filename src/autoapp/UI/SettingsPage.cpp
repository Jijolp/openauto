/*
 *  This file is part of openauto project.
 *  Copyright (C) 2018 f1x.studio (Michal Szwaj)
 *
 *  openauto is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  openauto is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with openauto. If not, see <http://www.gnu.org/licenses/>.
 */

#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QStyleOption>
#include <QSvgRenderer>
#include <QVBoxLayout>

#include <f1x/openauto/Common/Log.hpp>
#include <f1x/openauto/autoapp/Configuration/Configuration.hpp>
#include <f1x/openauto/autoapp/Configuration/IConfiguration.hpp>
#include <f1x/openauto/autoapp/Projection/InputSourceKeycodes.hpp>
#include <f1x/openauto/autoapp/UI/SettingsPage.hpp>
#include <f1x/openauto/autoapp/UI/SettingsBridge.hpp>
#include <f1x/openauto/autoapp/UI/UiConstants.hpp>

using namespace f1x::openauto::autoapp::configuration;

namespace f1x
{
namespace openauto
{
    namespace autoapp
    {
        namespace ui
        {

            // ============================================================================
            // SettingsDetailView — scrollable detail list for one category
            // ============================================================================

            class SettingsDetailView : public QWidget
            {
                Q_OBJECT
              public:
                explicit SettingsDetailView(QWidget* parent = nullptr)
                    : QWidget(parent)
                    , scrollArea_(new QScrollArea(this))
                    , contentWidget_(new QWidget())
                    , contentLayout_(new QVBoxLayout(contentWidget_))
                    , backButton_(nullptr)
                {
                    setupUI();
                }

                void setBackButton(QPushButton* btn) { backButton_ = btn; }
                QVBoxLayout* contentLayout() { return contentLayout_; }
                void clear()
                {
                    while (contentLayout_->count())
                    {
                        auto item = contentLayout_->takeAt(0);
                        if (item->widget())
                            item->widget()->deleteLater();
                        delete item;
                    }
                }

              signals:
                void backRequested();

              private:
                void setupUI()
                {
                    auto* layout = new QVBoxLayout(this);
                    layout->setContentsMargins(0, 0, 0, 0);
                    layout->setSpacing(0);

                    scrollArea_->setWidgetResizable(true);
                    scrollArea_->setFrameShape(QFrame::NoFrame);
                    scrollArea_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
                    scrollArea_->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
                    scrollArea_->setWidget(contentWidget_);

                    // Add STATUS_BAR_HEIGHT to top margin so content isn't hidden under status bar
                    contentLayout_->setContentsMargins(UiConstants::HOME_OUTER_MARGIN,
                                                       UiConstants::STATUS_BAR_HEIGHT + UiConstants::HOME_OUTER_MARGIN,
                                                       UiConstants::HOME_OUTER_MARGIN,
                                                       UiConstants::HOME_OUTER_MARGIN);
                    contentLayout_->setSpacing(8);
                    contentLayout_->addStretch();

                    layout->addWidget(scrollArea_, 1);
                }

                QScrollArea* scrollArea_;
                QWidget* contentWidget_;
                QVBoxLayout* contentLayout_;
                QPushButton* backButton_;
            };

            // ============================================================================
            // SettingsPage implementation
            // ============================================================================

            SettingsPage::SettingsPage(SettingsBridge* settingsBridge,
                                       projection::CanManager::Pointer canManager,
                                       QWidget* parent)
                : QWidget(parent)
                , settingsBridge_(settingsBridge)
                , config_(settingsBridge ? settingsBridge->configuration() : nullptr)
                , canManager_(std::move(canManager))
            {
                setupUI();
                buildCategoriesView();
                buildDetailViews();
                buildActionBar();
                showCategoriesView();

                // Timer for live CAN data updates (every 1 second)
                if (canManager_)
                {
                    canUpdateTimer_ = new QTimer(this);
                    canUpdateTimer_->setInterval(1000);
                    connect(canUpdateTimer_, &QTimer::timeout, this, &SettingsPage::updateCANLabels);
                    canUpdateTimer_->start();
                    // Initial update
                    updateCANLabels();
                }
            }

            SettingsPage::~SettingsPage() = default;

            void SettingsPage::setupUI()
            {
                mainLayout_ = new QVBoxLayout(this);
                mainLayout_->setContentsMargins(0, 0, 0, 0);
                mainLayout_->setSpacing(0);

                // View stack: categories (0) / detail (1)
                viewStack_ = new QStackedWidget(this);
                mainLayout_->addWidget(viewStack_, 1);

                // Action bar at bottom
                actionBar_ = new QWidget(this);
                actionBar_->setObjectName(QStringLiteral("settingsActionBar"));
                actionBarLayout_ = new QHBoxLayout(actionBar_);
                actionBarLayout_->setContentsMargins(UiConstants::HOME_OUTER_MARGIN,
                                                     UiConstants::HOME_OUTER_MARGIN,
                                                     UiConstants::HOME_OUTER_MARGIN,
                                                     UiConstants::HOME_OUTER_MARGIN);
                actionBarLayout_->setSpacing(12);

                // backButton_ created lazily in detail view only
                backButton_ = nullptr;

                // Cancel button (Retour) - on the left in categories, next to chevron in detail
                cancelButton_ = new QPushButton(QStringLiteral("Retour"), actionBar_);
                cancelButton_->setObjectName(QStringLiteral("actionButtonSecondary"));
                cancelButton_->setMinimumHeight(UiConstants::STATUS_BAR_HEIGHT + 8);
                cancelButton_->setMinimumWidth(100);
                connect(cancelButton_, &QPushButton::clicked, this, &SettingsPage::onCancel);

                // Dirty indicator
                dirtyIndicator_ = new QLabel(actionBar_);
                dirtyIndicator_->setObjectName(QStringLiteral("dirtyIndicator"));
                dirtyIndicator_->setText(QStringLiteral("●"));
                dirtyIndicator_->setVisible(false);
                dirtyIndicator_->setAlignment(Qt::AlignCenter);

                // Save button
                saveButton_ = new QPushButton(QStringLiteral("Enregistrer"), actionBar_);
                saveButton_->setObjectName(QStringLiteral("actionButtonPrimary"));
                saveButton_->setMinimumHeight(UiConstants::STATUS_BAR_HEIGHT + 8);
                saveButton_->setMinimumWidth(120);
                connect(saveButton_, &QPushButton::clicked, this, &SettingsPage::onSave);

                // Layout: cancelButton | stretch | dirty | stretch | saveButton
                // backButton (chevron) inserted at position 0 in detail view only
                actionBarLayout_->addWidget(cancelButton_);
                actionBarLayout_->addStretch();
                actionBarLayout_->addWidget(dirtyIndicator_);
                actionBarLayout_->addStretch();
                actionBarLayout_->addWidget(saveButton_);

                mainLayout_->addWidget(actionBar_);
            }

            void SettingsPage::buildCategoriesView()
            {
                categoriesView_ = new QWidget();
                categoriesView_->setObjectName(QStringLiteral("settingsPage"));

                auto* layout = new QVBoxLayout(categoriesView_);
                layout->setContentsMargins(UiConstants::HOME_OUTER_MARGIN,
                                           UiConstants::STATUS_BAR_HEIGHT + UiConstants::HOME_OUTER_MARGIN,
                                           UiConstants::HOME_OUTER_MARGIN,
                                           UiConstants::HOME_OUTER_MARGIN);
                layout->setSpacing(8);

                // Version label
                auto* version =
                    new QLabel(QStringLiteral("Version logicielle : v%1 (build %2)")
                                   .arg(QString::fromLatin1(UiConstants::APP_VERSION), QString::fromLatin1(__DATE__)),
                               categoriesView_);
                version->setObjectName(QStringLiteral("versionLabel"));
                version->setProperty("class", "pageSubtitle");
                layout->addWidget(version);

                // Grid container
                QWidget* gridContainer = new QWidget(categoriesView_);
                categoriesGrid_ = new QGridLayout(gridContainer);
                categoriesGrid_->setSpacing(UiConstants::HOME_GRID_SPACING);
                categoriesGrid_->setContentsMargins(0, 0, 0, 0);

                // Load icons
                const QString iconBasePath =
                    QCoreApplication::applicationDirPath() + QStringLiteral("/../assets/icons/");

                for (int i = 0; i < CAT_COUNT; ++i)
                {
                    const auto& info = CATEGORIES[i];
                    auto* tile = new QPushButton(gridContainer);
                    tile->setObjectName(QStringLiteral("settingsTile"));
                    tile->setProperty("categoryIndex", i);
                    tile->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
                    tile->setMinimumHeight(150);
                    tile->setCursor(Qt::PointingHandCursor);

                    // Tile layout: icon + title + subtitle + chevron
                    auto* tileLayout = new QVBoxLayout(tile);
                    tileLayout->setContentsMargins(20, 20, 20, 20);
                    tileLayout->setSpacing(8);
                    tileLayout->setAlignment(Qt::AlignTop | Qt::AlignLeft);

                    // Icon
                    QLabel* iconLabel = new QLabel(tile);
                    iconLabel->setObjectName(QStringLiteral("settingsTileIcon"));
                    iconLabel->setFixedSize(32, 32);
                    iconLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

                    QString iconPath = iconBasePath + info.iconName + QStringLiteral(".svg");
                    if (QFile::exists(iconPath))
                    {
                        QSvgRenderer renderer(iconPath);
                        QPixmap pixmap(32, 32);
                        pixmap.fill(Qt::transparent);
                        QPainter painter(&pixmap);
                        renderer.render(&painter, QRectF(0, 0, 32, 32));
                        iconLabel->setPixmap(pixmap);
                    }

                    // Title
                    QLabel* titleLabel = new QLabel(info.title, tile);
                    titleLabel->setObjectName(QStringLiteral("settingsTileTitle"));
                    titleLabel->setWordWrap(true);

                    // Subtitle (current state)
                    QLabel* subtitleLabel = new QLabel(info.subtitle, tile);
                    subtitleLabel->setObjectName(QStringLiteral("settingsTileSubtitle"));
                    subtitleLabel->setWordWrap(true);
                    subtitleLabel->setProperty("dynamic", true); // Will be updated on refresh

                    tileLayout->addWidget(iconLabel);
                    tileLayout->addWidget(titleLabel);
                    tileLayout->addWidget(subtitleLabel);
                    tileLayout->addStretch();

                    connect(tile, &QPushButton::clicked, this, [this, i]() { onCategorySelected(i); });

                    categoryTiles_.append(tile);
                    categoriesGrid_->addWidget(tile, i / 2, i % 2);
                }

                // 2 columns, stretch equally
                categoriesGrid_->setColumnStretch(0, 1);
                categoriesGrid_->setColumnStretch(1, 1);
                categoriesGrid_->setRowStretch(0, 1);
                categoriesGrid_->setRowStretch(1, 1);
                categoriesGrid_->setRowStretch(2, 1);

                layout->addWidget(gridContainer, 1);

                viewStack_->addWidget(categoriesView_);
            }

            void SettingsPage::buildDetailViews()
            {
                detailStack_ = new QStackedWidget();

                for (int i = 0; i < CAT_COUNT; ++i)
                {
                    auto* detailView = new SettingsDetailView();
                    detailView->setBackButton(backButton_); // Not used directly, but kept for reference

                    detailViews_.append(detailView);
                    detailStack_->addWidget(detailView);
                }

                viewStack_->addWidget(detailStack_);
            }

            void SettingsPage::buildActionBar()
            {
                // Already built in setupUI()
            }

            void SettingsPage::showCategoriesView()
            {
                currentView_ = VIEW_CATEGORIES;
                viewStack_->setCurrentIndex(VIEW_CATEGORIES);
                detailStack_->setCurrentIndex(0);
                currentCategory_ = -1;
                updateActionBarForView(VIEW_CATEGORIES);
                emit categoryTitleChanged(QStringLiteral("PARAMÈTRES"));
            }

            void SettingsPage::showDetailView(int categoryIndex)
            {
                if (categoryIndex < 0 || categoryIndex >= CAT_COUNT)
                    return;

                currentView_ = VIEW_DETAIL;
                currentCategory_ = categoryIndex;
                detailStack_->setCurrentIndex(categoryIndex);
                viewStack_->setCurrentIndex(VIEW_DETAIL);
                loadCategoryIntoDetail(categoryIndex);
                updateActionBarForView(VIEW_DETAIL);
                emit categoryTitleChanged(CATEGORIES[categoryIndex].title);
            }

            void SettingsPage::updateActionBarForView(ViewMode mode)
            {
                bool isDetail = (mode == VIEW_DETAIL);
                cancelButton_->setVisible(true);
                saveButton_->setVisible(true);
                dirtyIndicator_->setVisible(isDirty_);

                if (isDetail)
                {
                    // Create backButton lazily if not exists
                    if (!backButton_)
                    {
                        backButton_ = new QPushButton(actionBar_);
                        backButton_->setObjectName(QStringLiteral("actionButtonSecondary"));
                        QString iconPath = QCoreApplication::applicationDirPath() + QStringLiteral("/../assets/icons/chevron-left.svg");
                        backButton_->setIcon(QIcon(iconPath));
                        backButton_->setIconSize(QSize(24, 24));
                        backButton_->setFixedSize(UiConstants::SETTINGS_BACK_BUTTON_SIZE,
                                                  UiConstants::SETTINGS_BACK_BUTTON_SIZE);
                        backButton_->setToolTip(QStringLiteral("Retour aux catégories"));
                        connect(backButton_, &QPushButton::clicked, this, &SettingsPage::onDetailBack);
                    }
                    // Insert at position 0 (leftmost)
                    if (actionBarLayout_->indexOf(backButton_) == -1)
                    {
                        actionBarLayout_->insertWidget(0, backButton_);
                    }
                    backButton_->show();
                    cancelButton_->setText(QStringLiteral("Retour"));
                    saveButton_->setText(QStringLiteral("Enregistrer"));
                }
                else
                {
                    // Remove and delete backButton completely
                    if (backButton_)
                    {
                        if (actionBarLayout_->indexOf(backButton_) != -1)
                        {
                            actionBarLayout_->removeWidget(backButton_);
                        }
                        backButton_->deleteLater();
                        backButton_ = nullptr;
                    }
                    cancelButton_->setText(QStringLiteral("Retour"));
                    saveButton_->setText(QStringLiteral("Enregistrer"));
                }
            }

            void SettingsPage::markDirty(bool dirty)
            {
                isDirty_ = dirty;
                dirtyIndicator_->setVisible(dirty);
            }

            void SettingsPage::loadCategoryIntoDetail(int categoryIndex)
            {
                if (categoryIndex < 0 || categoryIndex >= CAT_COUNT)
                    return;

                auto* detailView = detailViews_[categoryIndex];
                detailView->clear();

                Category cat = static_cast<Category>(categoryIndex);

                // Build rows based on category
                switch (cat)
                {
                    case CAT_GENERAL:
                        buildGeneralDetail(detailView);
                        break;
                    case CAT_VIDEO_DISPLAY:
                        buildVideoDisplayDetail(detailView);
                        break;
                    case CAT_AUDIO:
                        buildAudioDetail(detailView);
                        break;
                    case CAT_INPUTS_BUTTONS:
                        buildInputsButtonsDetail(detailView);
                        break;
                    case CAT_VEHICLE_CAN:
                        buildVehicleCANDetail(detailView);
                        break;
                    case CAT_SYSTEM:
                    default:
                        buildSystemDetail(detailView);
                        break;
                }

                detailView->contentLayout()->addStretch();
            }

            // ============================================================================
            // Detail builders per category
            // ============================================================================

            void SettingsPage::buildGeneralDetail(SettingsDetailView* view)
            {
                if (!config_)
                    return;

                // Sens de circulation
                QStringList trafficOptions = {QStringLiteral("Conduite à gauche"), QStringLiteral("Conduite à droite")};
                int trafficIndex =
                    (config_->getHandednessOfTrafficType() == configuration::HandednessOfTrafficType::LEFT_HAND_DRIVE)
                        ? 0
                        : 1;
                auto* row = createSegmentedRow(
                    QStringLiteral("Sens de circulation"), trafficOptions, trafficIndex, "handedness");
                connect(row, &QWidget::destroyed, this, [this]() { markDirty(true); });
                view->contentLayout()->addWidget(row);

                // Horloge
                auto* clockRow =
                    createSwitchRow(QStringLiteral("Afficher l'horloge"), config_->showClock(), "showClock");
                connect(clockRow, &QWidget::destroyed, this, [this]() { markDirty(true); });
                view->contentLayout()->addWidget(clockRow);
            }

            void SettingsPage::buildVideoDisplayDetail(SettingsDetailView* view)
            {
                if (!config_)
                    return;

                // Résolution
                QStringList resOptions = {QStringLiteral("480p"), QStringLiteral("720p"), QStringLiteral("1080p")};
                int resIndex = static_cast<int>(config_->getVideoResolution());
                auto* resRow =
                    createSegmentedRow(QStringLiteral("Résolution vidéo"), resOptions, resIndex, "videoResolution");
                connect(resRow, &QWidget::destroyed, this, [this]() { markDirty(true); });
                view->contentLayout()->addWidget(resRow);

                // FPS
                QStringList fpsOptions = {QStringLiteral("60 i/s"), QStringLiteral("30 i/s")};
                int fpsIndex = (config_->getVideoFPS() == aasdk::proto::enums::VideoFPS::_60) ? 0 : 1;
                auto* fpsRow =
                    createSegmentedRow(QStringLiteral("Images par seconde"), fpsOptions, fpsIndex, "videoFPS");
                connect(fpsRow, &QWidget::destroyed, this, [this]() { markDirty(true); });
                view->contentLayout()->addWidget(fpsRow);

                // DPI
                auto* dpiRow =
                    createSliderRow(QStringLiteral("DPI écran"), config_->getScreenDPI(), 80, 400, "screenDPI");
                connect(dpiRow, &QWidget::destroyed, this, [this]() { markDirty(true); });
                view->contentLayout()->addWidget(dpiRow);

                // Advanced (collapsed) - Marge vidéo, OMX layer
                // For now, show them but visually distinct
                auto* marginWRow = createStepperRow(QStringLiteral("Marge vidéo largeur"),
                                                    config_->getVideoMargins().width(),
                                                    0,
                                                    200,
                                                    "videoMarginWidth");
                connect(marginWRow, &QWidget::destroyed, this, [this]() { markDirty(true); });
                view->contentLayout()->addWidget(marginWRow);

                auto* marginHRow = createStepperRow(QStringLiteral("Marge vidéo hauteur"),
                                                    config_->getVideoMargins().height(),
                                                    0,
                                                    200,
                                                    "videoMarginHeight");
                connect(marginHRow, &QWidget::destroyed, this, [this]() { markDirty(true); });
                view->contentLayout()->addWidget(marginHRow);

                auto* omxRow = createStepperRow(
                    QStringLiteral("Couche OMX (RPi)"), config_->getOMXLayerIndex(), 0, 10, "omxLayer");
                connect(omxRow, &QWidget::destroyed, this, [this]() { markDirty(true); });
                view->contentLayout()->addWidget(omxRow);
            }

            void SettingsPage::buildAudioDetail(SettingsDetailView* view)
            {
                if (!config_)
                    return;

                // Backend audio
                QStringList backendOptions = {QStringLiteral("RtAudio"), QStringLiteral("Qt")};
                int backendIndex =
                    (config_->getAudioOutputBackendType() == configuration::AudioOutputBackendType::RTAUDIO) ? 0 : 1;
                auto* backendRow =
                    createSegmentedRow(QStringLiteral("Backend audio"), backendOptions, backendIndex, "audioBackend");
                connect(backendRow, &QWidget::destroyed, this, [this]() { markDirty(true); });
                view->contentLayout()->addWidget(backendRow);

                // Canaux
                auto* musicRow = createSwitchRow(
                    QStringLiteral("Canal musique"), config_->musicAudioChannelEnabled(), "musicChannel");
                connect(musicRow, &QWidget::destroyed, this, [this]() { markDirty(true); });
                view->contentLayout()->addWidget(musicRow);

                auto* speechRow = createSwitchRow(
                    QStringLiteral("Canal voix"), config_->speechAudioChannelEnabled(), "speechChannel");
                connect(speechRow, &QWidget::destroyed, this, [this]() { markDirty(true); });
                view->contentLayout()->addWidget(speechRow);
            }

            void SettingsPage::buildInputsButtonsDetail(SettingsDetailView* view)
            {
                if (!config_)
                    return;

                // Tactile
                auto* touchRow = createSwitchRow(
                    QStringLiteral("Écran tactile activé"), config_->getTouchscreenEnabled(), "touchscreen");
                connect(touchRow, &QWidget::destroyed, this, [this]() { markDirty(true); });
                view->contentLayout()->addWidget(touchRow);

                // 16 boutons - grille de chips (from shared InputSourceKeycodes)
                QMap<QString, bool> buttonChips;
                const auto& buttonCodes = config_->getButtonCodes();
                auto hasCode = [&](aasdk::proto::enums::ButtonCode::Enum code)
                { return std::find(buttonCodes.begin(), buttonCodes.end(), code) != buttonCodes.end(); };

                // Use shared button code list — single source of truth for legacy Input channel
                const auto supportedCodes = projection::getSupportedButtonCodes();
                for (const auto& info : supportedCodes)
                {
                    buttonChips[QString(info.label)] = hasCode(info.code);
                }

                auto* chipsRow = createChipsGridRow(QStringLiteral("Boutons mappés"), buttonChips, "buttonCodes");
                connect(chipsRow, &QWidget::destroyed, this, [this]() { markDirty(true); });
                view->contentLayout()->addWidget(chipsRow);

                // Select all / none buttons
                auto* buttonRow = new QWidget();
                auto* buttonLayout = new QHBoxLayout(buttonRow);
                buttonLayout->setContentsMargins(0, 8, 0, 0);
                buttonLayout->setSpacing(8);

                auto* selectAllBtn = new QPushButton(QStringLiteral("Tout sélectionner"), buttonRow);
                selectAllBtn->setObjectName(QStringLiteral("actionButtonSecondary"));
                selectAllBtn->setMinimumHeight(40);
                connect(selectAllBtn,
                        &QPushButton::clicked,
                        [this, view]()
                        {
                            // Find all keyChips in the current detail view (safe: view persists)
                            auto chips = view->findChildren<QPushButton*>();
                            for (auto* chip : chips)
                            {
                                if (chip->objectName() == QStringLiteral("keyChip"))
                                {
                                    chip->setChecked(true);
                                }
                            }
                            markDirty(true);
                        });

                auto* selectNoneBtn = new QPushButton(QStringLiteral("Tout désélectionner"), buttonRow);
                selectNoneBtn->setObjectName(QStringLiteral("actionButtonSecondary"));
                selectNoneBtn->setMinimumHeight(40);
                connect(selectNoneBtn,
                        &QPushButton::clicked,
                        [this, view]()
                        {
                            auto chips = view->findChildren<QPushButton*>();
                            for (auto* chip : chips)
                            {
                                if (chip->objectName() == QStringLiteral("keyChip"))
                                {
                                    chip->setChecked(false);
                                }
                            }
                            markDirty(true);
                        });

                buttonLayout->addStretch();
                buttonLayout->addWidget(selectAllBtn);
                buttonLayout->addWidget(selectNoneBtn);
                buttonLayout->addStretch();

                view->contentLayout()->addWidget(buttonRow);
            }

            void SettingsPage::buildVehicleCANDetail(SettingsDetailView* view)
            {
                // Info rows (read-only for now)
                view->contentLayout()->addWidget(
                    createInfoRow(QStringLiteral("Interface CAN"), QStringLiteral("vcan0")));

                // État CAN - will be updated live
                canStatusLabel_ = createValueLabel(view, QStringLiteral("Non connecté"));
                view->contentLayout()->addWidget(createInfoRowWithValueLabel(QStringLiteral("État"), canStatusLabel_));

                view->contentLayout()->addWidget(
                    createInfoRow(QStringLiteral("Fichier mapping"), QStringLiteral("car/can_map.json")));

                // Live CAN data labels
                canLastFrameLabel_ = createValueLabel(view, QStringLiteral("—"));
                view->contentLayout()->addWidget(
                    createInfoRowWithValueLabel(QStringLiteral("Dernière trame"), canLastFrameLabel_));

                canTempLabel_ = createValueLabel(view, QStringLiteral("—°C"));
                view->contentLayout()->addWidget(
                    createInfoRowWithValueLabel(QStringLiteral("Température"), canTempLabel_));

                canNightLabel_ = createValueLabel(view, QStringLiteral("—"));
                view->contentLayout()->addWidget(
                    createInfoRowWithValueLabel(QStringLiteral("Mode nuit"), canNightLabel_));

                canIgnitionLabel_ = createValueLabel(view, QStringLiteral("—"));
                view->contentLayout()->addWidget(
                    createInfoRowWithValueLabel(QStringLiteral("Contact"), canIgnitionLabel_));

                canSpeedLabel_ = createValueLabel(view, QStringLiteral("— km/h"));
                view->contentLayout()->addWidget(
                    createInfoRowWithValueLabel(QStringLiteral("Vitesse"), canSpeedLabel_));

                canRpmLabel_ = createValueLabel(view, QStringLiteral("— tr/min"));
                view->contentLayout()->addWidget(createInfoRowWithValueLabel(QStringLiteral("RPM"), canRpmLabel_));
            }

            void SettingsPage::buildSystemDetail(SettingsDetailView* view)
            {
                view->contentLayout()->addWidget(
                    createInfoRow(QStringLiteral("Version"),
                                  QStringLiteral("v%1").arg(QString::fromLatin1(UiConstants::APP_VERSION))));
                view->contentLayout()->addWidget(createInfoRow(QStringLiteral("Build"), QString::fromLatin1(__DATE__)));
                view->contentLayout()->addWidget(
                    createInfoRow(QStringLiteral("Qt"), QStringLiteral("%1").arg(QT_VERSION_STR)));

                // Reset button
                auto* resetRow = new QWidget();
                auto* resetLayout = new QHBoxLayout(resetRow);
                resetLayout->setContentsMargins(0, 16, 0, 0);

                auto* resetBtn = new QPushButton(QStringLiteral("Réinitialiser aux valeurs par défaut"), resetRow);
                resetBtn->setObjectName(QStringLiteral("actionButtonSecondary"));
                resetBtn->setMinimumHeight(48);
                resetBtn->setStyleSheet(QStringLiteral("color: #D71920; border-color: #D71920;"));
                connect(resetBtn,
                        &QPushButton::clicked,
                        [this]()
                        {
                            if (settingsBridge_)
                            {
                                QMetaObject::invokeMethod(settingsBridge_, "onResetToDefaults", Qt::QueuedConnection);
                            }
                        });

                resetLayout->addStretch();
                resetLayout->addWidget(resetBtn);
                resetLayout->addStretch();

                view->contentLayout()->addWidget(resetRow);
            }

            // ============================================================================
            // Row builders
            // ============================================================================

            QWidget* SettingsPage::createSegmentedRow(const QString& label,
                                                      const QStringList& options,
                                                      int currentIndex,
                                                      const char* property)
            {
                auto* row = new QWidget();
                row->setObjectName(QStringLiteral("settingsRow"));
                row->setProperty("configProperty", QString(property));

                auto* layout = new QHBoxLayout(row);
                layout->setContentsMargins(16, 12, 16, 12);
                layout->setSpacing(12);

                QLabel* lbl = new QLabel(label, row);
                lbl->setObjectName(QStringLiteral("settingsRowLabel"));
                lbl->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
                lbl->setMinimumWidth(180);
                layout->addWidget(lbl);

                layout->addStretch();

                // Segmented control container
                QWidget* segContainer = new QWidget(row);
                segContainer->setObjectName(QStringLiteral("segmentedControl"));
                auto* segLayout = new QHBoxLayout(segContainer);
                segLayout->setContentsMargins(4, 4, 4, 4);
                segLayout->setSpacing(4);

                for (int i = 0; i < options.size(); ++i)
                {
                    auto* btn = new QPushButton(options[i], segContainer);
                    btn->setObjectName(QStringLiteral("segmentedButton"));
                    btn->setCheckable(true);
                    btn->setChecked(i == currentIndex);
                    btn->setProperty("segIndex", i);
                    btn->setProperty("configProperty", QString(property));
                    btn->setMinimumWidth(80);
                    btn->setMinimumHeight(48);
                    connect(btn,
                            &QPushButton::toggled,
                            this,
                            [this, btn, i, property](bool checked)
                            {
                                if (checked)
                                {
                                    // Uncheck siblings
                                    auto siblings = btn->parentWidget()->findChildren<QPushButton*>();
                                    for (auto* sib : siblings)
                                    {
                                        if (sib != btn && sib->property("configProperty") == property)
                                            sib->setChecked(false);
                                    }
                                    // Apply to config
                                    applySegmentedProperty(property, i);
                                    markDirty(true);
                                }
                            });
                    segLayout->addWidget(btn);
                }

                layout->addWidget(segContainer);
                return row;
            }

            QWidget* SettingsPage::createSwitchRow(const QString& label, bool checked, const char* property)
            {
                auto* row = new QWidget();
                row->setObjectName(QStringLiteral("settingsRow"));
                row->setProperty("configProperty", QString(property));

                auto* layout = new QHBoxLayout(row);
                layout->setContentsMargins(16, 12, 16, 12);
                layout->setSpacing(12);

                QLabel* lbl = new QLabel(label, row);
                lbl->setObjectName(QStringLiteral("settingsRowLabel"));
                lbl->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
                lbl->setMinimumWidth(180);
                layout->addWidget(lbl);

                layout->addStretch();

                // Custom switch (styled via QSS #switchTrack / #switchThumb)
                QPushButton* switchBtn = new QPushButton(row);
                switchBtn->setObjectName(QStringLiteral("switchTrack"));
                switchBtn->setCheckable(true);
                switchBtn->setChecked(checked);
                switchBtn->setFixedSize(56, 32);
                switchBtn->setProperty("configProperty", QString(property));
                connect(switchBtn,
                        &QPushButton::toggled,
                        this,
                        [this, switchBtn, property](bool checked)
                        {
                            applySwitchProperty(property, checked);
                            markDirty(true);
                        });

                layout->addWidget(switchBtn);
                return row;
            }

            QWidget*
            SettingsPage::createStepperRow(const QString& label, int value, int min, int max, const char* property)
            {
                auto* row = new QWidget();
                row->setObjectName(QStringLiteral("settingsRow"));
                row->setProperty("configProperty", QString(property));

                auto* layout = new QHBoxLayout(row);
                layout->setContentsMargins(16, 12, 16, 12);
                layout->setSpacing(12);

                QLabel* lbl = new QLabel(label, row);
                lbl->setObjectName(QStringLiteral("settingsRowLabel"));
                lbl->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
                lbl->setMinimumWidth(180);
                layout->addWidget(lbl);

                layout->addStretch();

                // Minus button
                auto* minusBtn = new QPushButton(QStringLiteral("−"), row);
                minusBtn->setObjectName(QStringLiteral("stepperButton"));
                minusBtn->setFixedSize(48, 48);
                minusBtn->setProperty("stepDelta", -1);
                minusBtn->setProperty("configProperty", QString(property));
                minusBtn->setProperty("stepMin", min);
                minusBtn->setProperty("stepMax", max);
                connect(minusBtn,
                        &QPushButton::clicked,
                        this,
                        [this, minusBtn, property]()
                        {
                            applyStepperProperty(property,
                                                 minusBtn->property("stepDelta").toInt(),
                                                 minusBtn->property("stepMin").toInt(),
                                                 minusBtn->property("stepMax").toInt());
                            markDirty(true);
                        });

                // Value display
                auto* valueLabel = new QLabel(QString::number(value), row);
                valueLabel->setObjectName(QStringLiteral("stepperValue"));
                valueLabel->setAlignment(Qt::AlignCenter);
                valueLabel->setMinimumWidth(60);
                valueLabel->setProperty("configProperty", QString(property));

                // Store for O(1) updates instead of findChildren
                stepperValueLabels_[property] = valueLabel;

                // Plus button
                auto* plusBtn = new QPushButton(QStringLiteral("+"), row);
                plusBtn->setObjectName(QStringLiteral("stepperButton"));
                plusBtn->setFixedSize(48, 48);
                plusBtn->setProperty("stepDelta", 1);
                plusBtn->setProperty("configProperty", QString(property));
                plusBtn->setProperty("stepMin", min);
                plusBtn->setProperty("stepMax", max);
                connect(plusBtn,
                        &QPushButton::clicked,
                        this,
                        [this, plusBtn, property]()
                        {
                            applyStepperProperty(property,
                                                 plusBtn->property("stepDelta").toInt(),
                                                 plusBtn->property("stepMin").toInt(),
                                                 plusBtn->property("stepMax").toInt());
                            markDirty(true);
                        });

                layout->addWidget(minusBtn);
                layout->addWidget(valueLabel);
                layout->addWidget(plusBtn);

                return row;
            }

            QWidget*
            SettingsPage::createSliderRow(const QString& label, int value, int min, int max, const char* property)
            {
                auto* row = new QWidget();
                row->setObjectName(QStringLiteral("settingsRow"));
                row->setProperty("configProperty", QString(property));

                auto* layout = new QHBoxLayout(row);
                layout->setContentsMargins(16, 12, 16, 12);
                layout->setSpacing(12);

                QLabel* lbl = new QLabel(label, row);
                lbl->setObjectName(QStringLiteral("settingsRowLabel"));
                lbl->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
                lbl->setMinimumWidth(180);
                layout->addWidget(lbl);

                layout->addStretch();

                auto* slider = new QSlider(Qt::Horizontal, row);
                slider->setRange(min, max);
                slider->setValue(value);
                slider->setMinimumWidth(200);
                slider->setProperty("configProperty", QString(property));
                connect(slider,
                        &QSlider::valueChanged,
                        this,
                        [this, slider, property](int val)
                        {
                            applySliderProperty(property, val);
                            markDirty(true);
                        });

                auto* valueLabel = new QLabel(QString::number(value), row);
                valueLabel->setObjectName(QStringLiteral("settingsRowValue"));
                valueLabel->setMinimumWidth(50);
                valueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

                layout->addWidget(slider);
                layout->addWidget(valueLabel);

                return row;
            }

            QWidget* SettingsPage::createChipsGridRow(const QString& label,
                                                      const QMap<QString, bool>& chips,
                                                      const char* property)
            {
                auto* row = new QWidget();
                row->setObjectName(QStringLiteral("settingsRow"));
                row->setProperty("configProperty", QString(property));

                auto* layout = new QVBoxLayout(row);
                layout->setContentsMargins(16, 12, 16, 12);
                layout->setSpacing(8);

                QLabel* lbl = new QLabel(label, row);
                lbl->setObjectName(QStringLiteral("settingsRowLabel"));
                layout->addWidget(lbl);

                // Grid of chips
                QWidget* gridWidget = new QWidget(row);
                QGridLayout* grid = new QGridLayout(gridWidget);
                grid->setSpacing(8);
                grid->setContentsMargins(0, 0, 0, 0);

                int col = 0, rowIdx = 0;
                for (auto it = chips.constBegin(); it != chips.constEnd(); ++it)
                {
                    auto* chip = new QPushButton(it.key(), gridWidget);
                    chip->setObjectName(QStringLiteral("keyChip"));
                    chip->setCheckable(true);
                    chip->setChecked(it.value());
                    chip->setProperty("chipKey", it.key());
                    chip->setProperty("configProperty", QString(property));
                    chip->setMinimumSize(48, 48);
                    connect(chip,
                            &QPushButton::toggled,
                            this,
                            [this, chip, property](bool checked)
                            {
                                applyChipProperty(property, chip->property("chipKey").toString(), checked);
                                markDirty(true);
                            });
                    grid->addWidget(chip, rowIdx, col);
                    col++;
                    if (col >= 4)
                    {
                        col = 0;
                        rowIdx++;
                    }
                }

                layout->addWidget(gridWidget);
                return row;
            }

            // Helper: create a value label for live updates (aligned right)
            QLabel* SettingsPage::createValueLabel(QWidget* parent, const QString& initialValue)
            {
                QLabel* valLabel = new QLabel(initialValue, parent);
                valLabel->setObjectName(QStringLiteral("settingsRowValue"));
                valLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
                return valLabel;
            }

            // Helper: create an info row with a pre-created value label
            QWidget* SettingsPage::createInfoRowWithValueLabel(const QString& label, QLabel* valLabel)
            {
                auto* row = new QWidget();
                row->setObjectName(QStringLiteral("settingsRow"));

                auto* layout = new QHBoxLayout(row);
                layout->setContentsMargins(16, 12, 16, 12);
                layout->setSpacing(12);

                QLabel* lbl = new QLabel(label, row);
                lbl->setObjectName(QStringLiteral("settingsRowLabel"));
                lbl->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
                lbl->setMinimumWidth(180);
                layout->addWidget(lbl);

                layout->addStretch();

                layout->addWidget(valLabel);

                return row;
            }

            QWidget* SettingsPage::createInfoRow(const QString& label, const QString& value)
            {
                auto* row = new QWidget();
                row->setObjectName(QStringLiteral("settingsRow"));

                auto* layout = new QHBoxLayout(row);
                layout->setContentsMargins(16, 12, 16, 12);
                layout->setSpacing(12);

                QLabel* lbl = new QLabel(label, row);
                lbl->setObjectName(QStringLiteral("settingsRowLabel"));
                lbl->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
                lbl->setMinimumWidth(180);
                layout->addWidget(lbl);

                layout->addStretch();

                QLabel* valLabel = new QLabel(value, row);
                valLabel->setObjectName(QStringLiteral("settingsRowValue"));
                valLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
                layout->addWidget(valLabel);

                return row;
            }

            // ============================================================================
            // Configuration application
            // ============================================================================

            void SettingsPage::applySegmentedProperty(const char* property, int index)
            {
                if (!config_)
                    return;

                QString prop(property);
                if (prop == "handedness")
                {
                    config_->setHandednessOfTrafficType(index == 0
                                                            ? configuration::HandednessOfTrafficType::LEFT_HAND_DRIVE
                                                            : configuration::HandednessOfTrafficType::RIGHT_HAND_DRIVE);
                }
                else if (prop == "videoResolution")
                {
                    aasdk::proto::enums::VideoResolution::Enum res;
                    switch (index)
                    {
                        case 0:
                            res = aasdk::proto::enums::VideoResolution::_480p;
                            break;
                        case 1:
                            res = aasdk::proto::enums::VideoResolution::_720p;
                            break;
                        case 2:
                            res = aasdk::proto::enums::VideoResolution::_1080p;
                            break;
                        default:
                            res = aasdk::proto::enums::VideoResolution::_720p;
                            break;
                    }
                    config_->setVideoResolution(res);
                }
                else if (prop == "videoFPS")
                {
                    config_->setVideoFPS(index == 0 ? aasdk::proto::enums::VideoFPS::_60
                                                    : aasdk::proto::enums::VideoFPS::_30);
                }
                else if (prop == "audioBackend")
                {
                    config_->setAudioOutputBackendType(index == 0 ? configuration::AudioOutputBackendType::RTAUDIO
                                                                  : configuration::AudioOutputBackendType::QT);
                }
                else if (prop == "screenDPI")
                {
                    // Handled by slider
                }
            }

            void SettingsPage::applySwitchProperty(const char* property, bool checked)
            {
                if (!config_)
                    return;

                QString prop(property);
                if (prop == "showClock")
                    config_->showClock(checked);
                else if (prop == "musicChannel")
                    config_->setMusicAudioChannelEnabled(checked);
                else if (prop == "speechChannel")
                    config_->setSpeechAudioChannelEnabled(checked);
                else if (prop == "touchscreen")
                    config_->setTouchscreenEnabled(checked);
            }

            void SettingsPage::applyStepperProperty(const char* property, int delta, int min, int max)
            {
                if (!config_)
                    return;

                QString prop(property);
                if (prop == "videoMarginWidth")
                {
                    int val = config_->getVideoMargins().width() + delta;
                    val = qBound(min, val, max);
                    config_->setVideoMargins(QRect(config_->getVideoMargins().x(),
                                                   config_->getVideoMargins().y(),
                                                   val,
                                                   config_->getVideoMargins().height()));
                    // Update value label
                    updateStepperValueLabel(property, val);
                }
                else if (prop == "videoMarginHeight")
                {
                    int val = config_->getVideoMargins().height() + delta;
                    val = qBound(min, val, max);
                    config_->setVideoMargins(QRect(config_->getVideoMargins().x(),
                                                   config_->getVideoMargins().y(),
                                                   config_->getVideoMargins().width(),
                                                   val));
                    updateStepperValueLabel(property, val);
                }
                else if (prop == "omxLayer")
                {
                    int val = config_->getOMXLayerIndex() + delta;
                    val = qBound(min, val, max);
                    config_->setOMXLayerIndex(val);
                    updateStepperValueLabel(property, val);
                }
                else if (prop == "screenDPI")
                {
                    // Handled by slider
                }
            }

            void SettingsPage::applySliderProperty(const char* property, int value)
            {
                if (!config_)
                    return;

                QString prop(property);
                if (prop == "screenDPI")
                {
                    config_->setScreenDPI(static_cast<size_t>(value));
                    // Update value label
                }
            }

            void SettingsPage::applyChipProperty(const char* property, const QString& key, bool checked)
            {
                if (!config_ || QString(property) != QLatin1String("buttonCodes"))
                    return;

                // Map key back to ButtonCode
                static const QMap<QString, aasdk::proto::enums::ButtonCode::Enum> KEY_TO_CODE = {
                    {"⏭", aasdk::proto::enums::ButtonCode::NEXT},
                    {"⏮", aasdk::proto::enums::ButtonCode::PREV},
                    {"⏯", aasdk::proto::enums::ButtonCode::TOGGLE_PLAY},
                    {"▶", aasdk::proto::enums::ButtonCode::PLAY},
                    {"⏸", aasdk::proto::enums::ButtonCode::PAUSE},
                    {"🏠", aasdk::proto::enums::ButtonCode::HOME},
                    {"↩", aasdk::proto::enums::ButtonCode::BACK},
                    {"⏎", aasdk::proto::enums::ButtonCode::ENTER},
                    {"↑", aasdk::proto::enums::ButtonCode::UP},
                    {"↓", aasdk::proto::enums::ButtonCode::DOWN},
                    {"←", aasdk::proto::enums::ButtonCode::LEFT},
                    {"→", aasdk::proto::enums::ButtonCode::RIGHT},
                    {"🎤", aasdk::proto::enums::ButtonCode::MICROPHONE_1},
                    {"📞", aasdk::proto::enums::ButtonCode::CALL_END},
                    {"☎", aasdk::proto::enums::ButtonCode::PHONE},
                    {"🔄", aasdk::proto::enums::ButtonCode::SCROLL_WHEEL},
                };

                auto it = KEY_TO_CODE.find(key);
                if (it == KEY_TO_CODE.end())
                    return;

                auto codes = config_->getButtonCodes();
                auto codeIt = std::find(codes.begin(), codes.end(), it.value());
                if (checked && codeIt == codes.end())
                {
                    codes.push_back(it.value());
                }
                else if (!checked && codeIt != codes.end())
                {
                    codes.erase(codeIt);
                }
                config_->setButtonCodes(codes);
            }

            void SettingsPage::updateStepperValueLabel(const char* property, int value)
            {
                // O(1) lookup via stored map
                auto it = stepperValueLabels_.find(property);
                if (it != stepperValueLabels_.end())
                {
                    it.value()->setText(QString::number(value));
                }
            }

            // ============================================================================
            // Slots
            // ============================================================================

            void SettingsPage::onCategorySelected(int categoryIndex)
            {
                showDetailView(categoryIndex);
            }

            void SettingsPage::onDetailBack()
            {
                showCategoriesView();
                markDirty(false); // Discard changes on back
            }

            void SettingsPage::onSave()
            {
                if (settingsBridge_)
                {
                    QMetaObject::invokeMethod(settingsBridge_, "onSave", Qt::QueuedConnection);
                }
                emit saveRequested();
                markDirty(false);
                showCategoriesView();
            }

            void SettingsPage::onCancel()
            {
                if (currentView_ == VIEW_DETAIL)
                {
                    showCategoriesView();
                    markDirty(false);
                }
                else
                {
                    emit cancelRequested();
                }
            }

            void SettingsPage::onValueChanged()
            {
                markDirty(true);
            }

            void SettingsPage::refreshFromConfig()
            {
                // Update category subtitles with current config values
                if (!settingsBridge_)
                    return;

                config_ = settingsBridge_->configuration();
                if (!config_)
                {
                    // Fallback: try to get from the actual Configuration instance
                    // The Configuration is created in main() and we need access to it
                }

                // Update category tile subtitles dynamically
                for (int i = 0; i < categoryTiles_.size(); ++i)
                {
                    QLabel* subtitle = categoryTiles_[i]->findChild<QLabel*>(QStringLiteral("settingsTileSubtitle"));
                    if (subtitle && subtitle->property("dynamic").toBool())
                    {
                        subtitle->setText(buildCategorySubtitle(static_cast<Category>(i)));
                    }
                }

                // If in detail view, reload it
                if (currentView_ == VIEW_DETAIL && currentCategory_ >= 0)
                {
                    loadCategoryIntoDetail(currentCategory_);
                }
            }

            QString SettingsPage::buildCategorySubtitle(Category cat)
            {
                if (!config_)
                    return CATEGORIES[cat].subtitle;

                switch (cat)
                {
                    case CAT_GENERAL:
                    {
                        QString traffic = (config_->getHandednessOfTrafficType()
                                           == configuration::HandednessOfTrafficType::LEFT_HAND_DRIVE)
                                              ? QStringLiteral("Conduite à gauche")
                                              : QStringLiteral("Conduite à droite");
                        QString clock =
                            config_->showClock() ? QStringLiteral("Horloge ON") : QStringLiteral("Horloge OFF");
                        return traffic + QStringLiteral(" · ") + clock;
                    }

                    case CAT_VIDEO_DISPLAY:
                    {
                        QString res;
                        switch (config_->getVideoResolution())
                        {
                            case aasdk::proto::enums::VideoResolution::_480p:
                                res = QStringLiteral("480p");
                                break;
                            case aasdk::proto::enums::VideoResolution::_720p:
                                res = QStringLiteral("720p");
                                break;
                            case aasdk::proto::enums::VideoResolution::_1080p:
                                res = QStringLiteral("1080p");
                                break;
                            default:
                                res = QStringLiteral("?");
                                break;
                        }
                        QString fps = (config_->getVideoFPS() == aasdk::proto::enums::VideoFPS::_60)
                                          ? QStringLiteral("60 i/s")
                                          : QStringLiteral("30 i/s");
                        QString dpi = QString::number(config_->getScreenDPI());
                        return res + QStringLiteral(" · ") + fps + QStringLiteral(" · ") + dpi;
                    }

                    case CAT_AUDIO:
                    {
                        QString backend =
                            (config_->getAudioOutputBackendType() == configuration::AudioOutputBackendType::RTAUDIO)
                                ? QStringLiteral("RtAudio")
                                : QStringLiteral("Qt");
                        int channels = 0;
                        if (config_->musicAudioChannelEnabled())
                            channels++;
                        if (config_->speechAudioChannelEnabled())
                            channels++;
                        return backend + QStringLiteral(" · ") + QString::number(channels) + QStringLiteral(" canaux");
                    }

                    case CAT_INPUTS_BUTTONS:
                    {
                        int count = config_->getButtonCodes().size();
                        return QStringLiteral("%1 touches mappées").arg(count);
                    }

                    case CAT_VEHICLE_CAN:
                    {
                        if (canManager_)
                        {
                            auto state = canManager_->getState();
                            if (state.ignitionKnown || state.nightKnown || state.tempKnown)
                            {
                                return QStringLiteral("vcan0 · connecté");
                            }
                        }
                        return QStringLiteral("vcan0 · non connecté");
                    }

                    case CAT_SYSTEM:
                    default:
                        return QStringLiteral("v%1 · build %2")
                            .arg(QString::fromLatin1(UiConstants::APP_VERSION), QString::fromLatin1(__DATE__));
                }
                return QString();
            }

            void SettingsPage::updateCANLabels()
            {
                if (!canManager_)
                    return;

                auto state = canManager_->getState();

                // État connection
                if (canStatusLabel_)
                {
                    canStatusLabel_->setText(state.ignitionKnown || state.nightKnown || state.tempKnown
                                                 ? QStringLiteral("Connecté")
                                                 : QStringLiteral("Non connecté"));
                }

                // Dernière trame - show last updated data type
                if (canLastFrameLabel_)
                {
                    QString lastFrame;
                    if (state.ignitionKnown)
                        lastFrame = QStringLiteral("Contact");
                    else if (state.nightKnown)
                        lastFrame = QStringLiteral("Nuit");
                    else if (state.tempKnown)
                        lastFrame = QStringLiteral("Température");
                    else if (state.speed > 0)
                        lastFrame = QStringLiteral("Vitesse");
                    else if (state.rpm > 0)
                        lastFrame = QStringLiteral("RPM");
                    else
                        lastFrame = QStringLiteral("—");
                    canLastFrameLabel_->setText(lastFrame);
                }

                // Température
                if (canTempLabel_)
                {
                    canTempLabel_->setText(state.tempKnown ? QStringLiteral("%1°C").arg(state.tempC)
                                                           : QStringLiteral("—°C"));
                }

                // Mode nuit
                if (canNightLabel_)
                {
                    canNightLabel_->setText(state.nightKnown
                                                ? (state.nightOn ? QStringLiteral("Actif") : QStringLiteral("Inactif"))
                                                : QStringLiteral("—"));
                }

                // Contact
                if (canIgnitionLabel_)
                {
                    canIgnitionLabel_->setText(state.ignitionKnown
                                                   ? (state.ignitionOn ? QStringLiteral("ON") : QStringLiteral("OFF"))
                                                   : QStringLiteral("—"));
                }

                // Vitesse
                if (canSpeedLabel_)
                {
                    canSpeedLabel_->setText(state.speed > 0 ? QStringLiteral("%1 km/h").arg(state.speed, 0, 'f', 1)
                                                            : QStringLiteral("— km/h"));
                }

                // RPM
                if (canRpmLabel_)
                {
                    canRpmLabel_->setText(state.rpm > 0 ? QStringLiteral("%1 tr/min").arg(static_cast<int>(state.rpm))
                                                        : QStringLiteral("— tr/min"));
                }
            }

        } // namespace ui
    } // namespace autoapp
} // namespace openauto
} // namespace f1x
#include "SettingsPage.moc"
