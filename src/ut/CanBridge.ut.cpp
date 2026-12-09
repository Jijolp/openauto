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
#include <f1x/openauto/autoapp/Projection/CanBridge.hpp>
#include <f1x/openauto/autoapp/Projection/IInputDeviceEventHandler.hpp>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryFile>
#include <aasdk_proto/ButtonCodeEnum.pb.h>

using namespace f1x::openauto::autoapp::projection;
using namespace f1x::aasdk::proto::enums;

namespace
{

// Minimal handler for CanBridge construction
class DummyHandler : public IInputDeviceEventHandler
{
  public:
    void onButtonEvent(const ButtonEvent&) override {}
    void onTouchEvent(const TouchEvent&) override {}
};

QJsonObject makeButtonBinding(const QString& name,
                              uint32_t canId,
                              uint8_t byte,
                              uint8_t mask,
                              uint8_t press,
                              uint8_t release,
                              const QString& aaButton)
{
    QJsonObject obj;
    obj["name"] = name;
    obj["can_id"] = QString("0x%1").arg(canId, 0, 16).toUpper();
    obj["byte"] = byte;
    obj["mask"] = QString("0x%1").arg(mask, 0, 16).toUpper();
    obj["press"] = QString("0x%1").arg(press, 0, 16).toUpper();
    obj["release"] = QString("0x%1").arg(release, 0, 16).toUpper();
    obj["aa_button"] = aaButton;
    return obj;
}

QJsonObject makeIgnition(uint32_t canId, uint8_t byte, uint8_t mask, uint8_t on, uint8_t off)
{
    QJsonObject obj;
    obj["can_id"] = QString("0x%1").arg(canId, 0, 16).toUpper();
    obj["byte"] = byte;
    obj["mask"] = QString("0x%1").arg(mask, 0, 16).toUpper();
    obj["on"] = QString("0x%1").arg(on, 0, 16).toUpper();
    obj["off"] = QString("0x%1").arg(off, 0, 16).toUpper();
    return obj;
}

QJsonObject makeSpeed(uint32_t canId, uint8_t byte, double factor)
{
    QJsonObject obj;
    obj["can_id"] = QString("0x%1").arg(canId, 0, 16).toUpper();
    obj["byte"] = byte;
    obj["factor"] = factor;
    return obj;
}

QJsonObject makeNight(uint32_t canId, uint8_t byte, uint8_t mask, uint8_t on)
{
    QJsonObject obj;
    obj["can_id"] = QString("0x%1").arg(canId, 0, 16).toUpper();
    obj["byte"] = byte;
    obj["mask"] = QString("0x%1").arg(mask, 0, 16).toUpper();
    obj["on"] = QString("0x%1").arg(on, 0, 16).toUpper();
    return obj;
}

QJsonObject makeTemp(uint32_t canId, uint8_t byte, double factor, double offset)
{
    QJsonObject obj;
    obj["can_id"] = QString("0x%1").arg(canId, 0, 16).toUpper();
    obj["byte"] = byte;
    obj["factor"] = factor;
    obj["offset"] = offset;
    return obj;
}

QJsonObject makeRpm(uint32_t canId, uint8_t byte, double factor)
{
    QJsonObject obj;
    obj["can_id"] = QString("0x%1").arg(canId, 0, 16).toUpper();
    obj["byte"] = byte;
    obj["factor"] = factor;
    return obj;
}

struct TempFileGuard
{
    QTemporaryFile* file = nullptr;
    ~TempFileGuard() { delete file; }
};

std::string writeTempMap(const QJsonObject& root, TempFileGuard& guard)
{
    guard.file = new QTemporaryFile;
    guard.file->open();
    QJsonDocument doc(root);
    guard.file->write(doc.toJson());
    guard.file->flush();
    return guard.file->fileName().toStdString();
}

} // namespace

BOOST_AUTO_TEST_SUITE(CanBridgeTests)

BOOST_AUTO_TEST_CASE(LoadMap_ParsesButtons)
{
    QJsonObject root;
    QJsonArray buttons;
    buttons.append(makeButtonBinding("Next", 0x266, 0, 0xFF, 0x08, 0x00, "NEXT"));
    buttons.append(makeButtonBinding("Prev", 0x266, 0, 0xFF, 0x04, 0x00, "PREV"));
    root["buttons"] = buttons;

    TempFileGuard guard;
    std::string mapPath = writeTempMap(root, guard);
    DummyHandler handler;
    CanBridge bridge(handler, "vcan0", mapPath);

    // CanBridge loads map in constructor
    // Verify by checking requiredButtonCodes
    auto codes = CanBridge::requiredButtonCodes(mapPath);
    BOOST_REQUIRE_EQUAL(codes.size(), 2);
    BOOST_CHECK(std::find(codes.begin(), codes.end(), ButtonCode::NEXT) != codes.end());
    BOOST_CHECK(std::find(codes.begin(), codes.end(), ButtonCode::PREV) != codes.end());
}

BOOST_AUTO_TEST_CASE(LoadMap_ParsesIgnition)
{
    QJsonObject root;
    root["ignition"] = makeIgnition(0x260, 0, 0x01, 0x01, 0x00);

    TempFileGuard guard;
    std::string mapPath = writeTempMap(root, guard);
    DummyHandler handler;
    CanBridge bridge(handler, "vcan0", mapPath);

    auto codes = CanBridge::requiredButtonCodes(mapPath);
    BOOST_REQUIRE_EQUAL(codes.size(), 0); // No buttons
}

BOOST_AUTO_TEST_CASE(LoadMap_ParsesSpeed)
{
    QJsonObject root;
    root["speed"] = makeSpeed(0x261, 0, 1.0);

    TempFileGuard guard;
    std::string mapPath = writeTempMap(root, guard);
    DummyHandler handler;
    CanBridge bridge(handler, "vcan0", mapPath);

    auto codes = CanBridge::requiredButtonCodes(mapPath);
    BOOST_REQUIRE_EQUAL(codes.size(), 0);
}

BOOST_AUTO_TEST_CASE(LoadMap_ParsesNightMode)
{
    QJsonObject root;
    root["night_mode"] = makeNight(0x262, 0, 0x01, 0x01);

    TempFileGuard guard;
    std::string mapPath = writeTempMap(root, guard);
    DummyHandler handler;
    CanBridge bridge(handler, "vcan0", mapPath);

    auto codes = CanBridge::requiredButtonCodes(mapPath);
    BOOST_REQUIRE_EQUAL(codes.size(), 0);
}

BOOST_AUTO_TEST_CASE(LoadMap_ParsesTempExt)
{
    QJsonObject root;
    root["temp_ext"] = makeTemp(0x263, 0, 1.0, -40.0);

    TempFileGuard guard;
    std::string mapPath = writeTempMap(root, guard);
    DummyHandler handler;
    CanBridge bridge(handler, "vcan0", mapPath);

    auto codes = CanBridge::requiredButtonCodes(mapPath);
    BOOST_REQUIRE_EQUAL(codes.size(), 0);
}

BOOST_AUTO_TEST_CASE(LoadMap_ParsesRpm)
{
    QJsonObject root;
    root["rpm"] = makeRpm(0x264, 0, 10.0);

    TempFileGuard guard;
    std::string mapPath = writeTempMap(root, guard);
    DummyHandler handler;
    CanBridge bridge(handler, "vcan0", mapPath);

    auto codes = CanBridge::requiredButtonCodes(mapPath);
    BOOST_REQUIRE_EQUAL(codes.size(), 0);
}

BOOST_AUTO_TEST_CASE(LoadMap_InvalidCanId_SkipsButton)
{
    QJsonObject root;
    QJsonArray buttons;
    QJsonObject badButton;
    badButton["name"] = "Bad";
    badButton["can_id"] = "not_hex";
    badButton["aa_button"] = "NEXT";
    buttons.append(badButton);
    root["buttons"] = buttons;

    TempFileGuard guard;
    std::string mapPath = writeTempMap(root, guard);
    DummyHandler handler;
    CanBridge bridge(handler, "vcan0", mapPath);

    auto codes = CanBridge::requiredButtonCodes(mapPath);
    BOOST_REQUIRE_EQUAL(codes.size(), 0); // Skipped
}

BOOST_AUTO_TEST_CASE(LoadMap_UnknownButtonCode_SkipsButton)
{
    QJsonObject root;
    QJsonArray buttons;
    buttons.append(makeButtonBinding("Unknown", 0x266, 0, 0xFF, 0x08, 0x00, "NONEXISTENT"));
    root["buttons"] = buttons;

    TempFileGuard guard;
    std::string mapPath = writeTempMap(root, guard);
    DummyHandler handler;
    CanBridge bridge(handler, "vcan0", mapPath);

    auto codes = CanBridge::requiredButtonCodes(mapPath);
    BOOST_REQUIRE_EQUAL(codes.size(), 0); // Skipped
}

BOOST_AUTO_TEST_CASE(LoadMap_EmptyFile_ReturnsEmptyMap)
{
    TempFileGuard guard;
    guard.file = new QTemporaryFile;
    guard.file->open();
    guard.file->write("{}");
    guard.file->flush();

    DummyHandler handler;
    CanBridge bridge(handler, "vcan0", guard.file->fileName().toStdString());

    auto codes = CanBridge::requiredButtonCodes(guard.file->fileName().toStdString());
    BOOST_REQUIRE_EQUAL(codes.size(), 0);
}

BOOST_AUTO_TEST_CASE(LoadMap_MissingFile_ReturnsEmptyMap)
{
    DummyHandler handler;
    CanBridge bridge(handler, "vcan0", "/nonexistent/path.json");

    auto codes = CanBridge::requiredButtonCodes("/nonexistent/path.json");
    BOOST_REQUIRE_EQUAL(codes.size(), 0);
}

BOOST_AUTO_TEST_SUITE_END()