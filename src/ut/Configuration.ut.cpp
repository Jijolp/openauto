/*
 *  This file is part of openauto project.
 *  Copyright (C) 2018 f1x.studio (Michal Szwaj)
 *
 *  openauto is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with openauto. If not, see <http://www.gnu.org/licenses/>.
 */

#include <boost/test/unit_test.hpp>
#include <QTemporaryDir>
#include <QDir>
#include <aasdk_proto/VideoFPSEnum.pb.h>
#include <aasdk_proto/VideoResolutionEnum.pb.h>
#include <aasdk_proto/ButtonCodeEnum.pb.h>
#include <f1x/openauto/autoapp/Configuration/Configuration.hpp>

using namespace f1x::openauto::autoapp::configuration;
using namespace f1x::aasdk::proto::enums;

BOOST_AUTO_TEST_SUITE(ConfigurationTests)

BOOST_AUTO_TEST_CASE(DefaultValues)
{
    Configuration config;

    BOOST_CHECK_EQUAL(config.getHandednessOfTrafficType(), HandednessOfTrafficType::LEFT_HAND_DRIVE);
    BOOST_CHECK_EQUAL(config.showClock(), true);
    BOOST_CHECK_EQUAL(config.getVideoFPS(), VideoFPS::_60);
    BOOST_CHECK_EQUAL(config.getVideoResolution(), VideoResolution::_480p);
    BOOST_CHECK_EQUAL(config.getScreenDPI(), 140u);
    BOOST_CHECK_EQUAL(config.getOMXLayerIndex(), 1);
    auto margins = config.getVideoMargins();
    BOOST_CHECK_EQUAL(margins.x(), 0);
    BOOST_CHECK_EQUAL(margins.y(), 0);
    BOOST_CHECK_EQUAL(margins.width(), 0);
    BOOST_CHECK_EQUAL(margins.height(), 0);
    BOOST_CHECK_EQUAL(config.getTouchscreenEnabled(), true);
    BOOST_CHECK_EQUAL(config.getBluetoothAdapterType(), BluetoothAdapterType::NONE);
    BOOST_CHECK_EQUAL(config.getBluetoothRemoteAdapterAddress(), "");
    BOOST_CHECK_EQUAL(config.musicAudioChannelEnabled(), true);
    BOOST_CHECK_EQUAL(config.speechAudioChannelEnabled(), true);
    BOOST_CHECK_EQUAL(config.getAudioOutputBackendType(), AudioOutputBackendType::RTAUDIO);
}

BOOST_AUTO_TEST_CASE(SettersAndGetters_Handedness)
{
    Configuration config;

    config.setHandednessOfTrafficType(HandednessOfTrafficType::LEFT_HAND_DRIVE);
    BOOST_CHECK_EQUAL(config.getHandednessOfTrafficType(), HandednessOfTrafficType::LEFT_HAND_DRIVE);

    config.setHandednessOfTrafficType(HandednessOfTrafficType::RIGHT_HAND_DRIVE);
    BOOST_CHECK_EQUAL(config.getHandednessOfTrafficType(), HandednessOfTrafficType::RIGHT_HAND_DRIVE);
}

BOOST_AUTO_TEST_CASE(SettersAndGetters_Clock)
{
    Configuration config;

    config.showClock(false);
    BOOST_CHECK_EQUAL(config.showClock(), false);

    config.showClock(true);
    BOOST_CHECK_EQUAL(config.showClock(), true);
}

BOOST_AUTO_TEST_CASE(SettersAndGetters_VideoFPS)
{
    Configuration config;

    config.setVideoFPS(VideoFPS::_30);
    BOOST_CHECK_EQUAL(config.getVideoFPS(), VideoFPS::_30);

    config.setVideoFPS(VideoFPS::_60);
    BOOST_CHECK_EQUAL(config.getVideoFPS(), VideoFPS::_60);
}

BOOST_AUTO_TEST_CASE(SettersAndGetters_VideoResolution)
{
    Configuration config;

    config.setVideoResolution(VideoResolution::_480p);
    BOOST_CHECK_EQUAL(config.getVideoResolution(), VideoResolution::_480p);

    config.setVideoResolution(VideoResolution::_1080p);
    BOOST_CHECK_EQUAL(config.getVideoResolution(), VideoResolution::_1080p);
}

BOOST_AUTO_TEST_CASE(SettersAndGetters_ScreenDPI)
{
    Configuration config;

    config.setScreenDPI(160);
    BOOST_CHECK_EQUAL(config.getScreenDPI(), 160u);

    config.setScreenDPI(240);
    BOOST_CHECK_EQUAL(config.getScreenDPI(), 240u);
}

BOOST_AUTO_TEST_CASE(SettersAndGetters_VideoMargins)
{
    Configuration config;

    config.setVideoMargins(QRect(10, 20, 30, 40));
    auto margins = config.getVideoMargins();
    BOOST_CHECK_EQUAL(margins.x(), 10);
    BOOST_CHECK_EQUAL(margins.y(), 20);
    BOOST_CHECK_EQUAL(margins.width(), 30);
    BOOST_CHECK_EQUAL(margins.height(), 40);

    config.setVideoMargins(QRect(0, 0, 0, 0));
    margins = config.getVideoMargins();
    BOOST_CHECK_EQUAL(margins.x(), 0);
    BOOST_CHECK_EQUAL(margins.y(), 0);
    BOOST_CHECK_EQUAL(margins.width(), 0);
    BOOST_CHECK_EQUAL(margins.height(), 0);
}

BOOST_AUTO_TEST_CASE(SettersAndGetters_Touchscreen)
{
    Configuration config;

    config.setTouchscreenEnabled(false);
    BOOST_CHECK_EQUAL(config.getTouchscreenEnabled(), false);

    config.setTouchscreenEnabled(true);
    BOOST_CHECK_EQUAL(config.getTouchscreenEnabled(), true);
}

BOOST_AUTO_TEST_CASE(SettersAndGetters_ButtonCodes)
{
    Configuration config;

    config.setButtonCodes({ButtonCode::NEXT, ButtonCode::PREV});
    auto codes = config.getButtonCodes();
    BOOST_REQUIRE_EQUAL(codes.size(), 2);
    BOOST_CHECK(std::find(codes.begin(), codes.end(), ButtonCode::NEXT) != codes.end());
    BOOST_CHECK(std::find(codes.begin(), codes.end(), ButtonCode::PREV) != codes.end());

    config.setButtonCodes({});
    BOOST_CHECK(config.getButtonCodes().empty());
}

BOOST_AUTO_TEST_CASE(SettersAndGetters_Bluetooth)
{
    Configuration config;

    config.setBluetoothAdapterType(BluetoothAdapterType::LOCAL);
    BOOST_CHECK_EQUAL(config.getBluetoothAdapterType(), BluetoothAdapterType::LOCAL);

    config.setBluetoothRemoteAdapterAddress("00:11:22:33:44:55");
    BOOST_CHECK_EQUAL(config.getBluetoothRemoteAdapterAddress(), "00:11:22:33:44:55");
}

BOOST_AUTO_TEST_CASE(SettersAndGetters_Audio)
{
    Configuration config;

    config.setMusicAudioChannelEnabled(false);
    BOOST_CHECK_EQUAL(config.musicAudioChannelEnabled(), false);

    config.setSpeechAudioChannelEnabled(false);
    BOOST_CHECK_EQUAL(config.speechAudioChannelEnabled(), false);

    config.setAudioOutputBackendType(AudioOutputBackendType::QT);
    BOOST_CHECK_EQUAL(config.getAudioOutputBackendType(), AudioOutputBackendType::QT);
}

BOOST_AUTO_TEST_CASE(ResetToDefaults)
{
    Configuration config;

    // Change some values
    config.setHandednessOfTrafficType(HandednessOfTrafficType::RIGHT_HAND_DRIVE);
    config.showClock(false);
    config.setVideoFPS(VideoFPS::_30);
    config.setScreenDPI(200);
    config.setVideoMargins(QRect(5, 5, 5, 5));
    config.setTouchscreenEnabled(false);

    config.reset();

    // Should be back to defaults
    BOOST_CHECK_EQUAL(config.getHandednessOfTrafficType(), HandednessOfTrafficType::LEFT_HAND_DRIVE);
    BOOST_CHECK_EQUAL(config.showClock(), true);
    BOOST_CHECK_EQUAL(config.getVideoFPS(), VideoFPS::_60);
    BOOST_CHECK_EQUAL(config.getScreenDPI(), 140u);
    auto margins = config.getVideoMargins();
    BOOST_CHECK_EQUAL(margins.x(), 0);
    BOOST_CHECK_EQUAL(margins.y(), 0);
    BOOST_CHECK_EQUAL(margins.width(), 0);
    BOOST_CHECK_EQUAL(margins.height(), 0);
    BOOST_CHECK_EQUAL(config.getTouchscreenEnabled(), true);
}

BOOST_AUTO_TEST_SUITE_END()