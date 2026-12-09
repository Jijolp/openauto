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
#include <QObject>
#include <f1x/openauto/autoapp/Configuration/IConfiguration.hpp>

namespace f1x
{
namespace openauto
{
namespace autoapp
{
namespace ui
{

/**
 * SettingsBridge — thin bridge between SettingsPage and IConfiguration.
 *
 * Replaces the old SettingsWindow (.ui + 1000+ lines) which was kept only
 * as a bridge. This class provides:
 *   - configuration() accessor for SettingsPage to read current values
 *   - onSave() slot: saves all settings from the new SettingsPage UI
 *   - onResetToDefaults() slot: resets configuration and emits signal
 *
 * SettingsPage connects its Save/Cancel buttons to these slots via
 * QMetaObject::invokeMethod (queued connection for thread safety).
 */
class SettingsBridge : public QObject
{
    Q_OBJECT
public:
    explicit SettingsBridge(configuration::IConfiguration::Pointer configuration, QObject* parent = nullptr);
    ~SettingsBridge() override = default;

    // Accessor for SettingsPage to read current configuration values
    configuration::IConfiguration::Pointer configuration() const { return configuration_; }

public slots:
    // Called when user presses Save in SettingsPage
    // Reads values from SettingsPage UI (via config_ in SettingsPage)
    // and writes them to IConfiguration, then saves to INI.
    void onSave();

    // Called when user presses Reset to Defaults in SettingsPage
    // Shows confirmation, then resets configuration to defaults.
    void onResetToDefaults();

signals:
    // Emitted after successful save
    void saved();
    // Emitted after reset to defaults
    void resetToDefaults();

private:
    configuration::IConfiguration::Pointer configuration_;
};

}
}
}
}