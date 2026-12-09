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

#pragma once

#include <memory>
#include <f1x/openauto/autoapp/Projection/InputEvent.hpp>

namespace f1x
{
namespace openauto
{
namespace autoapp
{
namespace projection
{

class IInputDeviceEventHandler:
    public std::enable_shared_from_this<IInputDeviceEventHandler>
{
public:
    virtual ~IInputDeviceEventHandler() = default;

    virtual void onButtonEvent(const ButtonEvent& event) = 0;
    virtual void onTouchEvent(const TouchEvent& event) = 0;
};

using IInputDeviceEventHandlerPtr = std::shared_ptr<IInputDeviceEventHandler>;
using IInputDeviceEventHandlerWeakPtr = std::weak_ptr<IInputDeviceEventHandler>;

}
}
}
}