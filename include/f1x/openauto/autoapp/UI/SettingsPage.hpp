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

#pragma once

#include <memory>
#include <QWidget>
#include <QStackedWidget>
#include <QTimer>
#include <f1x/openauto/autoapp/Configuration/IConfiguration.hpp>

class QPushButton;
class QLabel;
class QScrollArea;
class QVBoxLayout;
class QHBoxLayout;
class QGridLayout;
class QSlider;
class QSvgRenderer;
class QTimer;

#include <f1x/openauto/autoapp/Projection/CanManager.hpp>

namespace f1x
{
namespace openauto
{
namespace autoapp
{
namespace ui
{

class SettingsBridge;

// Forward declaration for the detail view
class SettingsDetailView;

/**
 * SettingsPage — New UI for settings (Phase 2), replacing the old .ui-based SettingsWindow.
 *
 * Architecture:
 *   - SettingsPage: top-level widget in the stack (owned by MainWindow)
 *   - SettingsCategoriesView: grid of 6 category tiles (Screen A)
 *   - SettingsDetailView: detail list for a selected category (Screen B)
 *   - SettingsActionBar: sticky bottom bar with Cancel/Save + dirty indicator (Screen C)
 *   - SettingsBridge: thin bridge to IConfiguration (load/save/mapping)
 *
 * Navigation:
 *   Categories view (initial) -> tap tile -> Detail view (push on internal stack)
 *   Detail view -> back button in action bar -> Categories view
 *   Action bar Save -> SettingsBridge::onSave() -> close -> back to previous page
 *   Action bar Cancel -> discard changes -> back to Categories view
 */
class SettingsPage : public QWidget
{
    Q_OBJECT
public:
    explicit SettingsPage(SettingsBridge* settingsBridge,
                       projection::CanManager::Pointer canManager = nullptr,
                       QWidget* parent = nullptr);
    ~SettingsPage() override;

    // Called when the page becomes visible (refresh from config)
    void refreshFromConfig();
    // Reset to categories view (used when re-entering settings from home)
    void resetToCategories();

signals:
    void saveRequested();
    void cancelRequested();
    void backToCategories();
    void categoryTitleChanged(const QString& title);

private slots:
    void onCategorySelected(int categoryIndex);
    void onSave();
    void onCancel();
    void onValueChanged();

private:
    enum Category : int
    {
        CAT_GENERAL = 0,
        CAT_VIDEO_DISPLAY = 1,
        CAT_AUDIO = 2,
        CAT_INPUTS_BUTTONS = 3,
        CAT_VEHICLE_CAN = 4,
        CAT_SYSTEM = 5,
        CAT_COUNT = 6
    };

    enum ViewMode : int
    {
        VIEW_CATEGORIES = 0,
        VIEW_DETAIL = 1
    };

    void setupUI();
    void buildCategoriesView();
    void buildDetailViews();
    void buildActionBar();
    void showCategoriesView();
    void showDetailView(int categoryIndex);
    void updateActionBarForView(ViewMode mode);
    void markDirty(bool dirty);
    void loadCategoryIntoDetail(int categoryIndex);

    // Detail builders per category
    void buildGeneralDetail(SettingsDetailView* view);
    void buildVideoDisplayDetail(SettingsDetailView* view);
    void buildAudioDetail(SettingsDetailView* view);
    void buildInputsButtonsDetail(SettingsDetailView* view);
    void buildVehicleCANDetail(SettingsDetailView* view);
    void buildSystemDetail(SettingsDetailView* view);

    // Helpers
    QString buildCategorySubtitle(Category cat);

    // Detail row builders
    QWidget* createSegmentedRow(const QString& label, const QStringList& options, int currentIndex, const char* property);
    QWidget* createSwitchRow(const QString& label, bool checked, const char* property);
    QWidget* createStepperRow(const QString& label, int value, int min, int max, const char* property);
    QWidget* createSliderRow(const QString& label, int value, int min, int max, const char* property);
    QWidget* createChipsGridRow(const QString& label, const QMap<QString, bool>& chips, const char* property);
    QWidget* createInfoRow(const QString& label, const QString& value);
    QLabel* createValueLabel(QWidget* parent, const QString& initialValue);
    QWidget* createInfoRowWithValueLabel(const QString& label, QLabel* valLabel);

    // Configuration application
    void applySegmentedProperty(const char* property, int index);
    void applySwitchProperty(const char* property, bool checked);
    void applyStepperProperty(const char* property, int delta, int min, int max);
    void applySliderProperty(const char* property, int value);
    void applyChipProperty(const char* property, const QString& key, bool checked);
    void updateStepperValueLabel(const char* property, int value);

    SettingsBridge* settingsBridge_;  // Not owned — bridge to IConfiguration
    configuration::IConfiguration::Pointer config_;

    // Main layout
    QVBoxLayout* mainLayout_ = nullptr;
    QStackedWidget* viewStack_ = nullptr;

    // View 0: Categories grid
    QWidget* categoriesView_ = nullptr;
    QGridLayout* categoriesGrid_ = nullptr;
    QVector<QPushButton*> categoryTiles_;

    // View 1: Detail views (one per category, stacked)
    QStackedWidget* detailStack_ = nullptr;
    QVector<SettingsDetailView*> detailViews_;

    // Action bar (always visible at bottom)
    QWidget* actionBar_ = nullptr;
    QHBoxLayout* actionBarLayout_ = nullptr;
    QPushButton* cancelButton_ = nullptr;
    QLabel* dirtyIndicator_ = nullptr;
    QPushButton* saveButton_ = nullptr;

    // State
    ViewMode currentView_ = VIEW_CATEGORIES;
    int currentCategory_ = -1;
    bool isDirty_ = false;

    // Category metadata
    struct CategoryInfo
    {
        const char* title;
        const char* subtitle;      // Current state summary
        const char* iconName;      // SVG file in assets/icons/
        const char* detailProperty; // For dynamic subtitle
    };
    static constexpr CategoryInfo CATEGORIES[CAT_COUNT] = {
        {"Général", "Écran, horloge", "general", ""},
        {"Vidéo & affichage", "720p · 60 i/s · 140", "video", ""},
        {"Audio", "RtAudio · 2 canaux", "audio", ""},
        {"Entrées & boutons", "16 touches mappées", "input", ""},
        {"Véhicule (CAN)", "vcan0 · non connecté", "car", ""},
        {"Système", "v0.9.0 · build", "settings", ""}
    };

    // CAN data labels for live updates (Vehicle CAN detail)
    QLabel* canStatusLabel_ = nullptr;
    QLabel* canLastFrameLabel_ = nullptr;
    QLabel* canTempLabel_ = nullptr;
    QLabel* canNightLabel_ = nullptr;
    QLabel* canIgnitionLabel_ = nullptr;
    QLabel* canSpeedLabel_ = nullptr;
    QLabel* canRpmLabel_ = nullptr;

    // Stepper value labels (property -> label) for O(1) updates
    QMap<QString, QLabel*> stepperValueLabels_;

    // CAN manager and update timer
    projection::CanManager::Pointer canManager_;
    QTimer* canUpdateTimer_ = nullptr;

    void updateCANLabels();
};

}
}
}
}
