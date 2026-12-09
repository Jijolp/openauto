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

enum class BluetoothAdapterType
{
    NONE,
    LOCAL,
    REMOTE
};

inline std::ostream& operator<<(std::ostream& os, BluetoothAdapterType value)
{
    switch(value)
    {
        case BluetoothAdapterType::NONE: return os << "NONE";
        case BluetoothAdapterType::LOCAL: return os << "LOCAL";
        case BluetoothAdapterType::REMOTE: return os << "REMOTE";
    }
    return os << "UNKNOWN";
}

}
}
}
}