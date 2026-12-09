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

#include <ostream>

namespace f1x
{
namespace openauto
{
namespace autoapp
{
namespace configuration
{

enum class HandednessOfTrafficType
{
    LEFT_HAND_DRIVE = 0,
    RIGHT_HAND_DRIVE = 1
};

inline std::ostream& operator<<(std::ostream& os, HandednessOfTrafficType value)
{
    switch(value)
    {
        case HandednessOfTrafficType::LEFT_HAND_DRIVE: return os << "LEFT_HAND_DRIVE";
        case HandednessOfTrafficType::RIGHT_HAND_DRIVE: return os << "RIGHT_HAND_DRIVE";
    }
    return os << "UNKNOWN";
}

}
}
}
}