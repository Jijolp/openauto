/*
*  This file is part of openauto project.
*  Copyright (C) 2018 f1x.studio (Michal Szwaj)
*
*  openauto is free software: you can redistribute it and/or modify
*  it under the terms of the GNU General Public License as published by
*  the Free Software Foundation; either version 3 of the License, or
*  (at your option) any later version.

*  openauto is distributed in the hope that it will be useful,
*  but WITHOUT ANY WARRANTY; without even the implied warranty of
*  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*  GNU General Public License for more details.
*
*  You should have received a copy of the GNU General Public License
*  along with openauto. If not, see <http://www.gnu.org/licenses/>.
*/

#include <f1x/aasdk/Channel/AV/MediaAudioServiceChannel.hpp>
#include <f1x/aasdk/Channel/AV/SpeechAudioServiceChannel.hpp>
#include <f1x/aasdk/Channel/AV/SystemAudioServiceChannel.hpp>
#include <f1x/openauto/Common/Log.hpp>
#include <f1x/openauto/autoapp/Projection/InputDevice.hpp>
#include <f1x/openauto/autoapp/Projection/OMXVideoOutput.hpp>
#include <f1x/openauto/autoapp/Projection/QtAudioInput.hpp>
#include <f1x/openauto/autoapp/Projection/QtAudioOutput.hpp>
#include <f1x/openauto/autoapp/Projection/QtVideoOutput.hpp>
#include <f1x/openauto/autoapp/Projection/RtAudioOutput.hpp>
#include <f1x/openauto/autoapp/Service/AudioInputService.hpp>
#include <f1x/openauto/autoapp/Service/BluetoothService.hpp>
#include <f1x/openauto/autoapp/Service/InputService.hpp>
#include <f1x/openauto/autoapp/Service/InputSourceService.hpp>
#include <f1x/openauto/autoapp/Service/MediaAudioService.hpp>
#include <f1x/openauto/autoapp/Service/SensorService.hpp>
#include <f1x/openauto/autoapp/Service/ServiceFactory.hpp>
#include <f1x/openauto/autoapp/Service/SpeechAudioService.hpp>
#include <f1x/openauto/autoapp/Service/SystemAudioService.hpp>
#include <f1x/openauto/autoapp/Service/VideoService.hpp>
#include <QApplication>
#include <QScreen>
#include <algorithm>
#ifdef USE_CAN
    #include <f1x/openauto/Common/Log.hpp>
    #include <f1x/openauto/autoapp/Projection/CanBridge.hpp>
#endif
#ifdef USE_BLUETOOTH
    #include <f1x/openauto/autoapp/Projection/LocalBluetoothDevice.hpp>
#endif
#include <f1x/openauto/autoapp/Projection/DummyBluetoothDevice.hpp>
#include <f1x/openauto/autoapp/Projection/RemoteBluetoothDevice.hpp>

namespace f1x
{
namespace openauto
{
    namespace autoapp
    {
        namespace service
        {

            ServiceFactory::ServiceFactory(boost::asio::io_context& ioService,
                                           configuration::IConfiguration::Pointer configuration,
                                           projection::CanManager::Pointer canManager)
                : ioService_(ioService)
                , configuration_(std::move(configuration))
                , canManager_(std::move(canManager))
            {
            }

            ServiceList ServiceFactory::create(aasdk::messenger::IMessenger::Pointer messenger)
            {
                ServiceList serviceList;

                projection::IAudioInput::Pointer audioInput(new projection::QtAudioInput(1, 16, 16000),
                                                            std::bind(&QObject::deleteLater, std::placeholders::_1));
                serviceList.emplace_back(
                    std::make_shared<AudioInputService>(ioService_, messenger, std::move(audioInput)));
                this->createAudioServices(serviceList, messenger);
                serviceList.emplace_back(std::make_shared<SensorService>(ioService_, messenger));
                serviceList.emplace_back(this->createVideoService(messenger));
                serviceList.emplace_back(this->createBluetoothService(messenger));
                this->createInputServices(serviceList, messenger);

                return serviceList;
            }

            IService::Pointer ServiceFactory::createVideoService(aasdk::messenger::IMessenger::Pointer messenger)
            {
#ifdef USE_OMX
                auto videoOutput(std::make_shared<projection::OMXVideoOutput>(configuration_));
#else
                projection::IVideoOutput::Pointer videoOutput(new projection::QtVideoOutput(configuration_),
                                                              std::bind(&QObject::deleteLater, std::placeholders::_1));
#endif
                return std::make_shared<VideoService>(ioService_, messenger, std::move(videoOutput));
            }

            IService::Pointer ServiceFactory::createBluetoothService(aasdk::messenger::IMessenger::Pointer messenger)
            {
                projection::IBluetoothDevice::Pointer bluetoothDevice;
                switch (configuration_->getBluetoothAdapterType())
                {
                    case configuration::BluetoothAdapterType::LOCAL:
#ifdef USE_BLUETOOTH
                        bluetoothDevice = projection::IBluetoothDevice::Pointer(
                            new projection::LocalBluetoothDevice(),
                            std::bind(&QObject::deleteLater, std::placeholders::_1));
#else
                        bluetoothDevice = std::make_shared<projection::DummyBluetoothDevice>();
#endif
                        break;

                    case configuration::BluetoothAdapterType::REMOTE:
                        bluetoothDevice = std::make_shared<projection::RemoteBluetoothDevice>(
                            configuration_->getBluetoothRemoteAdapterAddress());
                        break;

                    default:
                        bluetoothDevice = std::make_shared<projection::DummyBluetoothDevice>();
                        break;
                }

                return std::make_shared<BluetoothService>(ioService_, messenger, std::move(bluetoothDevice));
            }

            void ServiceFactory::createInputServices(ServiceList& serviceList,
                                                     aasdk::messenger::IMessenger::Pointer messenger)
            {
                // P3: CAN button codes are still declared in discovery so the phone binds them.
                // CanManager handles button events at app level now.
#ifdef USE_CAN
                {
                    const auto canCodes =
                        projection::CanManager::requiredButtonCodes(projection::CanManager::mapPathFromEnv());
                    auto buttonCodes = configuration_->getButtonCodes();
                    for (const auto code : canCodes)
                    {
                        if (std::find(buttonCodes.begin(), buttonCodes.end(), code) == buttonCodes.end())
                        {
                            buttonCodes.push_back(code);
                        }
                    }
                    configuration_->setButtonCodes(buttonCodes);
                    OPENAUTO_LOG(info) << "[ServiceFactory] CAN bridge on, declared keycodes: " << buttonCodes.size();
                }
#endif
                QRect videoGeometry;
                switch (configuration_->getVideoResolution())
                {
                    case aasdk::proto::enums::VideoResolution::_720p:
                        videoGeometry = QRect(0, 0, 1280, 720);
                        break;

                    case aasdk::proto::enums::VideoResolution::_1080p:
                        videoGeometry = QRect(0, 0, 1920, 1080);
                        break;

                    default:
                        videoGeometry = QRect(0, 0, 800, 480);
                        break;
                }

                // The touchscreen covers the video stream, but mouse coordinates
                // arrive in system-screen units: keep the real screen geometry as
                // the mapping divider (see InputDevice) and declare the video
                // geometry to the phone (see getTouchscreenGeometry).
                QScreen* screen = QGuiApplication::primaryScreen();
                QRect screenGeometry = screen == nullptr ? QRect(0, 0, 1, 1) : screen->geometry();
                projection::IInputDevice::Pointer inputDevice(std::make_shared<projection::InputDevice>(
                    *QApplication::instance(), configuration_, std::move(screenGeometry), std::move(videoGeometry)));

                // Dual input: legacy input (undisclosed since S3) + InputSource
                // (channel 8, AAP 1.6+). Both share the device and the binding
                // arbitration: the first bound channel stays active, the other is
                // suppressed.
                auto bindingState = std::make_shared<InputBindingState>();
                auto legacyInput = std::make_shared<InputService>(ioService_, messenger, inputDevice, bindingState);
                auto modernInput =
                    std::make_shared<InputSourceService>(ioService_, messenger, inputDevice, bindingState);

                // MISSION 1: Register both input services with CanManager for button events.
                // CanManager will forward button events only when session is active.
                // Pass shared_ptr so CanManager can track lifetime via weak_ptr.
                if (canManager_)
                {
                    canManager_->registerButtonHandler(legacyInput);
                    canManager_->registerButtonHandler(modernInput);
                    OPENAUTO_LOG(info) << "[ServiceFactory] Registered input services with CanManager.";
                }

                serviceList.emplace_back(std::move(legacyInput));
                serviceList.emplace_back(std::move(modernInput));
            }

            void ServiceFactory::createAudioServices(ServiceList& serviceList,
                                                     aasdk::messenger::IMessenger::Pointer messenger)
            {
                if (configuration_->musicAudioChannelEnabled())
                {
                    auto mediaAudioOutput =
                        configuration_->getAudioOutputBackendType() == configuration::AudioOutputBackendType::RTAUDIO
                            ? std::make_shared<projection::RtAudioOutput>(2, 16, 48000)
                            : projection::IAudioOutput::Pointer(
                                  new projection::QtAudioOutput(2, 16, 48000),
                                  std::bind(&QObject::deleteLater, std::placeholders::_1));

                    serviceList.emplace_back(
                        std::make_shared<MediaAudioService>(ioService_, messenger, std::move(mediaAudioOutput)));
                }

                if (configuration_->speechAudioChannelEnabled())
                {
                    auto speechAudioOutput =
                        configuration_->getAudioOutputBackendType() == configuration::AudioOutputBackendType::RTAUDIO
                            ? std::make_shared<projection::RtAudioOutput>(1, 16, 16000)
                            : projection::IAudioOutput::Pointer(
                                  new projection::QtAudioOutput(1, 16, 16000),
                                  std::bind(&QObject::deleteLater, std::placeholders::_1));

                    serviceList.emplace_back(
                        std::make_shared<SpeechAudioService>(ioService_, messenger, std::move(speechAudioOutput)));
                }

                auto systemAudioOutput =
                    configuration_->getAudioOutputBackendType() == configuration::AudioOutputBackendType::RTAUDIO
                        ? std::make_shared<projection::RtAudioOutput>(1, 16, 16000)
                        : projection::IAudioOutput::Pointer(new projection::QtAudioOutput(1, 16, 16000),
                                                            std::bind(&QObject::deleteLater, std::placeholders::_1));

                serviceList.emplace_back(
                    std::make_shared<SystemAudioService>(ioService_, messenger, std::move(systemAudioOutput)));
            }

        } // namespace service
    } // namespace autoapp
} // namespace openauto
} // namespace f1x
