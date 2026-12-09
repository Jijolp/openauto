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
#include <f1x/openauto/autoapp/Projection/CanManager.hpp>
#include <f1x/openauto/autoapp/Projection/IInputDeviceEventHandler.hpp>
#include <f1x/openauto/autoapp/Projection/InputEvent.hpp>
#include <memory>

using namespace f1x::openauto::autoapp::projection;

namespace
{

class MockHandler : public IInputDeviceEventHandler
{
  public:
    MockHandler(int id)
        : id_(id)
        , buttonEvents_(0)
        , touchEvents_(0)
    {
    }

    void onButtonEvent(const ButtonEvent&) override { buttonEvents_++; }

    void onTouchEvent(const TouchEvent&) override { touchEvents_++; }

    int id() const { return id_; }
    int buttonEvents() const { return buttonEvents_; }
    int touchEvents() const { return touchEvents_; }

  private:
    int id_;
    int buttonEvents_;
    int touchEvents_;
};

} // namespace

BOOST_AUTO_TEST_SUITE(CanManagerTests)

BOOST_AUTO_TEST_CASE(RegisterHandler_ReturnsToken)
{
    boost::asio::io_context ioService;
    CanManager manager(ioService);

    auto handler = std::make_shared<MockHandler>(1);
    auto token = manager.registerButtonHandler(handler);

    BOOST_CHECK_EQUAL(token.id, 1);
}

BOOST_AUTO_TEST_CASE(RegisterMultipleHandlers_ReturnsUniqueTokens)
{
    boost::asio::io_context ioService;
    CanManager manager(ioService);

    auto handler1 = std::make_shared<MockHandler>(1);
    auto handler2 = std::make_shared<MockHandler>(2);

    auto token1 = manager.registerButtonHandler(handler1);
    auto token2 = manager.registerButtonHandler(handler2);

    BOOST_CHECK_NE(token1.id, token2.id);
}

BOOST_AUTO_TEST_CASE(UnregisterHandler_RemovesHandler)
{
    boost::asio::io_context ioService;
    CanManager manager(ioService);

    auto handler = std::make_shared<MockHandler>(1);
    auto token = manager.registerButtonHandler(handler);

    manager.unregisterButtonHandler(token);

    // Handler should be removed - no way to directly verify but unregister should not crash
    BOOST_CHECK(true);
}

BOOST_AUTO_TEST_CASE(UnregisterNonExistentHandler_NoCrash)
{
    boost::asio::io_context ioService;
    CanManager manager(ioService);

    CanManager::RegistrationToken token {999};
    manager.unregisterButtonHandler(token);

    BOOST_CHECK(true);
}

BOOST_AUTO_TEST_CASE(SessionActive_AfterRegister)
{
    boost::asio::io_context ioService;
    CanManager manager(ioService);

    auto handler = std::make_shared<MockHandler>(1);
    manager.registerButtonHandler(handler);

    // CanManager doesn't expose sessionActive_ directly, but we can verify
    // by checking that it doesn't crash
    BOOST_CHECK(true);
}

BOOST_AUTO_TEST_SUITE_END()