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

#include <f1x/openauto/autoapp/Projection/CanBridge.hpp>

#ifdef USE_CAN
    #include <algorithm>
    #include <cerrno>
    #include <chrono>
    #include <cmath>
    #include <cstdlib>
    #include <cstring>
    #include <linux/can.h>
    #include <linux/can/raw.h>
    #include <net/if.h>
    #include <sys/ioctl.h>
    #include <sys/socket.h>
    #include <unistd.h>

    #include <QFile>
    #include <QJsonArray>
    #include <QJsonDocument>
    #include <QJsonObject>

    #include <f1x/openauto/Common/Log.hpp>
    #include <f1x/openauto/autoapp/Projection/CanBridge.hpp>
    // UI-2a: one-way night_mode notification (CanBridge emits, UI consumes;
    // no reverse coupling). This TU only builds with USE_CAN; HuEvents
    // itself is CAN-agnostic so OFF builds stay green.
    #include <f1x/openauto/autoapp/UI/HuEvents.hpp>

namespace f1x
{
namespace openauto
{
    namespace autoapp
    {
        namespace projection
        {

            namespace
            {

                const char* cCanInterfaceEnvVar = "OPENAUTO_CAN_IF";
                const char* cCanMapEnvVar = "OPENAUTO_CAN_MAP";
                const char* cDefaultInterface = "vcan0";
                const char* cDefaultMapPath = "car/can_map.json";

                // Static cache for parsed CAN maps (path -> CanMap)
                // Avoids re-parsing JSON on every CanBridge construction or requiredButtonCodes call.
                static std::unordered_map<std::string, CanMap> mapCache_;
                static std::mutex mapCacheMutex_;

                bool parseHex(const QJsonValue& value, uint32_t& out)
                {
                    bool ok = false;
                    if (value.isString())
                    {
                        out = value.toString().toUInt(&ok, 0);
                    }
                    else if (value.isDouble())
                    {
                        out = static_cast<uint32_t>(value.toInt());
                        ok = true;
                    }
                    return ok;
                }

                uint32_t parseHexOr(const QJsonObject& obj, const char* key, uint32_t fallback)
                {
                    uint32_t out = fallback;
                    if (obj.contains(key))
                    {
                        parseHex(obj.value(key), out);
                    }
                    return out;
                }

                bool parseButtonCode(const QString& name, aasdk::proto::enums::ButtonCode_Enum& out)
                {
                    // Exhaustive for this aasdk proto snapshot (ButtonCodeEnum.proto).
                    // NOTE: there are NO volume codes in this snapshot (no VOLUME_UP /
                    // VOLUME_DOWN / PLAY_PAUSE): use TOGGLE_PLAY + NEXT / PREV instead.
                    static const std::map<QString, aasdk::proto::enums::ButtonCode_Enum> table = {
                        {"NONE", aasdk::proto::enums::ButtonCode_Enum_NONE},
                        {"MICROPHONE_2", aasdk::proto::enums::ButtonCode_Enum_MICROPHONE_2},
                        {"MENU", aasdk::proto::enums::ButtonCode_Enum_MENU},
                        {"HOME", aasdk::proto::enums::ButtonCode_Enum_HOME},
                        {"BACK", aasdk::proto::enums::ButtonCode_Enum_BACK},
                        {"PHONE", aasdk::proto::enums::ButtonCode_Enum_PHONE},
                        {"CALL_END", aasdk::proto::enums::ButtonCode_Enum_CALL_END},
                        {"UP", aasdk::proto::enums::ButtonCode_Enum_UP},
                        {"DOWN", aasdk::proto::enums::ButtonCode_Enum_DOWN},
                        {"LEFT", aasdk::proto::enums::ButtonCode_Enum_LEFT},
                        {"RIGHT", aasdk::proto::enums::ButtonCode_Enum_RIGHT},
                        {"ENTER", aasdk::proto::enums::ButtonCode_Enum_ENTER},
                        {"VOLUME_UP", aasdk::proto::enums::ButtonCode_Enum_VOLUME_UP},
                        {"VOLUME_DOWN", aasdk::proto::enums::ButtonCode_Enum_VOLUME_DOWN},
                        {"MICROPHONE_1", aasdk::proto::enums::ButtonCode_Enum_MICROPHONE_1},
                        {"TOGGLE_PLAY", aasdk::proto::enums::ButtonCode_Enum_TOGGLE_PLAY},
                        {"NEXT", aasdk::proto::enums::ButtonCode_Enum_NEXT},
                        {"PREV", aasdk::proto::enums::ButtonCode_Enum_PREV},
                        {"PLAY", aasdk::proto::enums::ButtonCode_Enum_PLAY},
                        {"PAUSE", aasdk::proto::enums::ButtonCode_Enum_PAUSE},
                        {"SCROLL_WHEEL", aasdk::proto::enums::ButtonCode_Enum_SCROLL_WHEEL},
                    };

                    const auto it = table.find(name.toUpper());
                    if (it == table.end())
                    {
                        return false;
                    }
                    out = it->second;
                    return true;
                }

            } // namespace

            CanBridge::CanBridge(IInputDeviceEventHandler& eventHandler, std::string interfaceName, std::string mapPath)
                : eventHandler_(eventHandler)
                , interfaceName_(std::move(interfaceName))
                , mapPath_(std::move(mapPath))
                , map_(loadMap(mapPath_))
                , running_(false)
                , socket_(-1)
                , ignitionKnown_(false)
                , ignitionOn_(false)
                , nightKnown_(false)
                , nightOn_(false)
                , lastSpeed_(-1.0)
                , lastRpm_(-1.0)
                , tempKnown_(false)
                , lastTemp_(0)
            {
                OPENAUTO_LOG(info) << "[CanBridge] interface: " << interfaceName_ << ", map: " << mapPath_
                                   << ", buttons: " << map_.buttons.size()
                                   << ", ignition: " << (map_.ignition.present ? "yes" : "no")
                                   << ", speed: " << (map_.speed.present ? "yes" : "no")
                                   << ", night: " << (map_.nightMode.present ? "yes" : "no")
                                   << ", temp: " << (map_.tempExt.present ? "yes" : "no")
                                   << ", rpm: " << (map_.rpm.present ? "yes" : "no");
            }

            CanBridge::~CanBridge()
            {
                this->stop();
            }

            void CanBridge::start()
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (running_)
                {
                    return;
                }
                running_ = true;
                thread_ = std::thread(&CanBridge::run, this);
                OPENAUTO_LOG(info) << "[CanBridge] started.";
            }

            void CanBridge::stop()
            {
                const bool wasRunning = running_.exchange(false);
                this->closeSocket();
                std::lock_guard<std::mutex> lock(mutex_);
                if (thread_.joinable())
                {
                    thread_.join();
                }
                if (wasRunning)
                {
                    OPENAUTO_LOG(info) << "[CanBridge] stopped.";
                }
            }

            bool CanBridge::isRunning() const
            {
                return running_;
            }

            CanBridge::CanState CanBridge::getState() const
            {
                std::lock_guard<std::mutex> lock(mutex_);
                CanState state;
                state.ignitionKnown = ignitionKnown_;
                state.ignitionOn = ignitionOn_;
                state.nightKnown = nightKnown_;
                state.nightOn = nightOn_;
                state.speed = lastSpeed_;
                state.rpm = lastRpm_;
                state.tempKnown = tempKnown_;
                state.tempC = lastTemp_;
                return state;
            }

            void CanBridge::addEventHandler(IInputDeviceEventHandlerPtr eventHandler)
            {
                std::lock_guard<std::mutex> lock(mutex_);
                // Check if already registered (compare shared_ptr)
                if (std::find_if(extraHandlers_.begin(),
                                 extraHandlers_.end(),
                                 [&eventHandler](const IInputDeviceEventHandlerWeakPtr& wp)
                                 {
                                     if (auto sp = wp.lock())
                                         return sp == eventHandler;
                                     return false;
                                 })
                    == extraHandlers_.end())
                {
                    extraHandlers_.push_back(eventHandler);
                }
            }

            void CanBridge::removeEventHandler(const IInputDeviceEventHandlerWeakPtr& eventHandler)
            {
                std::lock_guard<std::mutex> lock(mutex_);
                auto it = std::find_if(extraHandlers_.begin(),
                                       extraHandlers_.end(),
                                       [&eventHandler](const IInputDeviceEventHandlerWeakPtr& wp)
                                       {
                                           auto sp1 = wp.lock();
                                           auto sp2 = eventHandler.lock();
                                           return sp1 && sp2 && sp1 == sp2;
                                       });
                if (it != extraHandlers_.end())
                {
                    extraHandlers_.erase(it);
                }
            }

            std::string CanBridge::interfaceFromEnv()
            {
                if (const char* value = std::getenv(cCanInterfaceEnvVar))
                {
                    if (value[0] != '\0')
                    {
                        return value;
                    }
                }
                return cDefaultInterface;
            }

            std::string CanBridge::mapPathFromEnv()
            {
                if (const char* value = std::getenv(cCanMapEnvVar))
                {
                    if (value[0] != '\0')
                    {
                        return value;
                    }
                }
                return cDefaultMapPath;
            }

            CanBridge::ButtonCodes CanBridge::requiredButtonCodes(const std::string& mapPath)
            {
                ButtonCodes codes;
                const CanMap map = loadMap(mapPath);
                for (const auto& button : map.buttons)
                {
                    if (std::find(codes.begin(), codes.end(), button.aaButton) == codes.end())
                    {
                        codes.push_back(button.aaButton);
                    }
                }
                return codes;
            }

            CanMap CanBridge::loadMap(const std::string& mapPath)
            {
                // Check cache first
                {
                    std::lock_guard<std::mutex> lock(mapCacheMutex_);
                    auto it = mapCache_.find(mapPath);
                    if (it != mapCache_.end())
                    {
                        OPENAUTO_LOG(debug) << "[CanBridge] using cached map for: " << mapPath;
                        return it->second;
                    }
                }

                CanMap map;

                QFile file(QString::fromStdString(mapPath));
                if (!file.open(QIODevice::ReadOnly))
                {
                    OPENAUTO_LOG(warning)
                        << "[CanBridge] cannot open map file: " << mapPath << " (buttons/events disabled).";
                    return map;
                }

                QJsonParseError parseError;
                const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
                if (parseError.error != QJsonParseError::NoError || !doc.isObject())
                {
                    OPENAUTO_LOG(warning) << "[CanBridge] malformed map file: " << mapPath << ": "
                                          << parseError.errorString().toStdString() << " (buttons/events disabled).";
                    return map;
                }

                const QJsonObject root = doc.object();
                const QJsonArray buttons = root.value("buttons").toArray();
                for (const auto& entry : buttons)
                {
                    const QJsonObject obj = entry.toObject();
                    uint32_t canId = 0;
                    if (!parseHex(obj.value("can_id"), canId))
                    {
                        OPENAUTO_LOG(warning) << "[CanBridge] button entry without valid can_id skipped.";
                        continue;
                    }

                    aasdk::proto::enums::ButtonCode_Enum code = aasdk::proto::enums::ButtonCode_Enum_NONE;
                    const QString codeName = obj.value("aa_button").toString();
                    if (!parseButtonCode(codeName, code) || code == aasdk::proto::enums::ButtonCode_Enum_NONE)
                    {
                        OPENAUTO_LOG(warning) << "[CanBridge] button entry with unknown aa_button \""
                                              << codeName.toStdString() << "\" skipped.";
                        continue;
                    }

                    CanButtonBinding binding;
                    binding.name = obj.value("name").toString("unnamed").toStdString();
                    binding.canId = canId;
                    binding.byteIndex = static_cast<uint8_t>(parseHexOr(obj, "byte", 0));
                    binding.mask = static_cast<uint8_t>(parseHexOr(obj, "mask", 0xFF));
                    binding.pressValue = static_cast<uint8_t>(parseHexOr(obj, "press", 0));
                    binding.releaseValue = static_cast<uint8_t>(parseHexOr(obj, "release", 0));
                    binding.aaButton = code;
                    map.buttons.push_back(std::move(binding));
                }

                if (root.contains("ignition") && root.value("ignition").isObject())
                {
                    const QJsonObject obj = root.value("ignition").toObject();
                    uint32_t canId = 0;
                    if (parseHex(obj.value("can_id"), canId))
                    {
                        map.ignition.present = true;
                        map.ignition.canId = canId;
                        map.ignition.byteIndex = static_cast<uint8_t>(parseHexOr(obj, "byte", 0));
                        map.ignition.mask = static_cast<uint8_t>(parseHexOr(obj, "mask", 0xFF));
                        map.ignition.onValue = static_cast<uint8_t>(parseHexOr(obj, "on", 0));
                        map.ignition.offValue = static_cast<uint8_t>(parseHexOr(obj, "off", 0));
                    }
                }

                if (root.contains("speed") && root.value("speed").isObject())
                {
                    const QJsonObject obj = root.value("speed").toObject();
                    uint32_t canId = 0;
                    if (parseHex(obj.value("can_id"), canId))
                    {
                        map.speed.present = true;
                        map.speed.canId = canId;
                        map.speed.byteIndex = static_cast<uint8_t>(parseHexOr(obj, "byte", 0));
                        map.speed.factor = obj.value("factor").toDouble(1.0);
                    }
                }

                if (root.contains("night_mode") && root.value("night_mode").isObject())
                {
                    const QJsonObject obj = root.value("night_mode").toObject();
                    uint32_t canId = 0;
                    if (parseHex(obj.value("can_id"), canId))
                    {
                        map.nightMode.present = true;
                        map.nightMode.canId = canId;
                        map.nightMode.byteIndex = static_cast<uint8_t>(parseHexOr(obj, "byte", 0));
                        map.nightMode.mask = static_cast<uint8_t>(parseHexOr(obj, "mask", 0xFF));
                        map.nightMode.onValue = static_cast<uint8_t>(parseHexOr(obj, "on", 0));
                    }
                }

                if (root.contains("temp_ext") && root.value("temp_ext").isObject())
                {
                    const QJsonObject obj = root.value("temp_ext").toObject();
                    uint32_t canId = 0;
                    if (parseHex(obj.value("can_id"), canId))
                    {
                        map.tempExt.present = true;
                        map.tempExt.canId = canId;
                        map.tempExt.byteIndex = static_cast<uint8_t>(parseHexOr(obj, "byte", 0));
                        map.tempExt.factor = obj.value("factor").toDouble(1.0);
                        map.tempExt.offset = obj.value("offset").toDouble(0.0);
                    }
                }

                if (root.contains("rpm") && root.value("rpm").isObject())
                {
                    const QJsonObject obj = root.value("rpm").toObject();
                    uint32_t canId = 0;
                    if (parseHex(obj.value("can_id"), canId))
                    {
                        map.rpm.present = true;
                        map.rpm.canId = canId;
                        map.rpm.byteIndex = static_cast<uint8_t>(parseHexOr(obj, "byte", 0));
                        map.rpm.factor = obj.value("factor").toDouble(10.0);
                    }
                }

                // Build button index: canId -> vector of button indices
                map.buttonIndex.clear();
                for (size_t i = 0; i < map.buttons.size(); ++i)
                {
                    map.buttonIndex[map.buttons[i].canId].push_back(i);
                }

                // Store in cache
                {
                    std::lock_guard<std::mutex> lock(mapCacheMutex_);
                    mapCache_.emplace(mapPath, map);
                }

                return map;
            }

            void CanBridge::run()
            {
                bool openFailedOnce = false;
                while (running_)
                {
                    if (socket_ < 0 && !this->openSocket())
                    {
                        // Interface missing (e.g. vcan0 not created yet): retry quietly.
                        if (!openFailedOnce)
                        {
                            OPENAUTO_LOG(warning)
                                << "[CanBridge] cannot open " << interfaceName_ << ", retrying until it appears.";
                            openFailedOnce = true;
                        }
                        std::this_thread::sleep_for(std::chrono::seconds(2));
                        continue;
                    }
                    openFailedOnce = false;

                    struct can_frame frame;
                    const ssize_t received = ::recv(socket_, &frame, sizeof(frame), 0);
                    if (!running_)
                    {
                        break;
                    }
                    if (received < 0)
                    {
                        if (errno == EAGAIN || errno == EWOULDBLOCK)
                        {
                            continue;
                        }
                        OPENAUTO_LOG(warning) << "[CanBridge] recv error, reopening socket.";
                        this->closeSocket();
                        continue;
                    }
                    if (static_cast<size_t>(received) < sizeof(frame))
                    {
                        continue;
                    }
                    this->handleFrame(frame.can_id & CAN_SFF_MASK, frame.data, frame.can_dlc);
                }
                this->closeSocket();
            }

            bool CanBridge::openSocket()
            {
                const int fd = ::socket(PF_CAN, SOCK_RAW, CAN_RAW);
                if (fd < 0)
                {
                    return false;
                }

                struct timeval timeout;
                timeout.tv_sec = 0;
                timeout.tv_usec = 500 * 1000;
                ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

                struct ifreq ifr;
                std::memset(&ifr, 0, sizeof(ifr));
                std::strncpy(ifr.ifr_name, interfaceName_.c_str(), IFNAMSIZ - 1);
                if (::ioctl(fd, SIOCGIFINDEX, &ifr) < 0)
                {
                    ::close(fd);
                    return false;
                }

                struct sockaddr_can addr;
                std::memset(&addr, 0, sizeof(addr));
                addr.can_family = AF_CAN;
                addr.can_ifindex = ifr.ifr_ifindex;
                if (::bind(fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0)
                {
                    ::close(fd);
                    return false;
                }

                socket_ = fd;
                OPENAUTO_LOG(info) << "[CanBridge] listening on " << interfaceName_ << ".";
                return true;
            }

            void CanBridge::closeSocket()
            {
                if (socket_ >= 0)
                {
                    ::shutdown(socket_, SHUT_RDWR);
                    ::close(socket_);
                    socket_ = -1;
                }
            }

            void CanBridge::handleFrame(uint32_t canId, const uint8_t* data, uint8_t dlc)
            {
                // O(1) lookup: only iterate buttons mapped to this canId
                auto it = map_.buttonIndex.find(canId);
                if (it != map_.buttonIndex.end())
                {
                    for (size_t i : it->second)
                    {
                        const auto& binding = map_.buttons[i];
                        if (binding.byteIndex >= dlc)
                        {
                            continue;
                        }

                        const uint8_t value = data[binding.byteIndex] & binding.mask;
                        const bool pressed = (value == (binding.pressValue & binding.mask));
                        const bool released = (value == (binding.releaseValue & binding.mask));
                        if (!pressed && !released)
                        {
                            continue;
                        }

                        const bool wasPressed = pressedState_[i];
                        if (pressed == wasPressed)
                        {
                            continue;
                        }
                        pressedState_[i] = pressed;

                        OPENAUTO_LOG(info)
                            << "[CanBridge] button " << binding.name << " (" << static_cast<int>(binding.aaButton)
                            << ") " << (pressed ? "PRESS" : "RELEASE");

                        ButtonEvent event;
                        event.type = pressed ? ButtonEventType::PRESS : ButtonEventType::RELEASE;
                        event.wheelDirection = WheelDirection::NONE;
                        event.code = binding.aaButton;
                        eventHandler_.onButtonEvent(event);
                        // Iterate extra handlers, lock weak_ptr and clean up expired
                        auto it = extraHandlers_.begin();
                        while (it != extraHandlers_.end())
                        {
                            if (auto handler = it->lock())
                            {
                                handler->onButtonEvent(event);
                                ++it;
                            }
                            else
                            {
                                // Handler destroyed, remove expired entry
                                OPENAUTO_LOG(info) << "[CanBridge] removing expired extra handler";
                                it = extraHandlers_.erase(it);
                            }
                        }
                    }
                }

                if (map_.ignition.present && map_.ignition.canId == canId && map_.ignition.byteIndex < dlc)
                {
                    const uint8_t value = data[map_.ignition.byteIndex] & map_.ignition.mask;
                    if (value == (map_.ignition.onValue & map_.ignition.mask)
                        || value == (map_.ignition.offValue & map_.ignition.mask))
                    {
                        const bool on = (value == (map_.ignition.onValue & map_.ignition.mask));
                        if (!ignitionKnown_ || on != ignitionOn_)
                        {
                            ignitionKnown_ = true;
                            ignitionOn_ = on;
                            OPENAUTO_LOG(info) << "[CanBridge] ignition " << (on ? "ON" : "OFF");
                            ui::HuEvents::notifyIgnition(on);
                        }
                    }
                }

                if (map_.speed.present && map_.speed.canId == canId && map_.speed.byteIndex < dlc)
                {
                    const double speed = data[map_.speed.byteIndex] * map_.speed.factor;
                    if (lastSpeed_ < 0.0 || std::fabs(speed - lastSpeed_) >= 1.0)
                    {
                        lastSpeed_ = speed;
                        OPENAUTO_LOG(info) << "[CanBridge] speed " << speed << " km/h.";
                        ui::HuEvents::notifySpeed(speed);
                    }
                }

                if (map_.rpm.present && map_.rpm.canId == canId && map_.rpm.byteIndex < dlc)
                {
                    const double rpm = data[map_.rpm.byteIndex] * map_.rpm.factor;
                    if (lastRpm_ < 0.0 || std::fabs(rpm - lastRpm_) >= 50.0)
                    {
                        lastRpm_ = rpm;
                        OPENAUTO_LOG(info) << "[CanBridge] rpm " << rpm << " (PLACEHOLDER byte0*factor).";
                        ui::HuEvents::notifyRpm(rpm);
                    }
                }

                if (map_.nightMode.present && map_.nightMode.canId == canId && map_.nightMode.byteIndex < dlc)
                {
                    const bool on = ((data[map_.nightMode.byteIndex] & map_.nightMode.mask)
                                     == (map_.nightMode.onValue & map_.nightMode.mask));
                    if (!nightKnown_ || on != nightOn_)
                    {
                        nightKnown_ = true;
                        nightOn_ = on;
                        OPENAUTO_LOG(info) << "[CanBridge] night mode " << (on ? "ON" : "OFF");
                        ui::HuEvents::notifyNightMode(on);
                    }
                }

                if (map_.tempExt.present && map_.tempExt.canId == canId && map_.tempExt.byteIndex < dlc)
                {
                    const int temp = static_cast<int>(
                        std::lround(data[map_.tempExt.byteIndex] * map_.tempExt.factor + map_.tempExt.offset));
                    if (!tempKnown_ || temp != lastTemp_)
                    {
                        tempKnown_ = true;
                        lastTemp_ = temp;
                        OPENAUTO_LOG(info) << "[CanBridge] temp_ext " << temp << "°C";
                        ui::HuEvents::notifyTempExt(temp);
                    }
                }
            }

        } // namespace projection
    } // namespace autoapp
} // namespace openauto
} // namespace f1x

#else // USE_CAN is OFF - no-op implementations

namespace f1x
{
namespace openauto
{
    namespace autoapp
    {
        namespace projection
        {

            // Forward declare the static methods to avoid linker errors when USE_CAN is OFF
            std::string CanBridge::interfaceFromEnv()
            {
                return "vcan0";
            }

            std::string CanBridge::mapPathFromEnv()
            {
                return "car/can_map.json";
            }

            CanBridge::ButtonCodes CanBridge::requiredButtonCodes(const std::string&)
            {
                return ButtonCodes {};
            }

            CanMap CanBridge::loadMap(const std::string&)
            {
                return CanMap {};
            }

            // No-op implementations for the instance methods
            CanBridge::CanBridge(IInputDeviceEventHandler&, std::string, std::string)
                : eventHandler_(*reinterpret_cast<IInputDeviceEventHandler*>(nullptr)) // dummy reference, never used
            {
            }

            CanBridge::~CanBridge() {}

            void CanBridge::start() {}

            void CanBridge::stop() {}

            bool CanBridge::isRunning() const
            {
                return false;
            }

            void CanBridge::addEventHandler(IInputDeviceEventHandler&) {}

            std::string CanBridge::interfaceFromEnv()
            {
                return "vcan0";
            }

            std::string CanBridge::mapPathFromEnv()
            {
                return "car/can_map.json";
            }

            CanBridge::ButtonCodes CanBridge::requiredButtonCodes(const std::string&)
            {
                return ButtonCodes {};
            }

            CanMap CanBridge::loadMap(const std::string&)
            {
                return CanMap {};
            }

        } // namespace projection
    } // namespace autoapp
} // namespace openauto
} // namespace f1x

#endif // USE_CAN
