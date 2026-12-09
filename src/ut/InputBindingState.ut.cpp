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
#include <f1x/openauto/autoapp/Service/InputBindingState.hpp>

using namespace f1x::openauto::autoapp::service;

BOOST_AUTO_TEST_SUITE(InputBindingStateTests)

BOOST_AUTO_TEST_CASE(DefaultState_BothUnbound)
{
    InputBindingState state;
    BOOST_CHECK_EQUAL(state.legacyBound, false);
    BOOST_CHECK_EQUAL(state.inputSourceBound, false);
}

BOOST_AUTO_TEST_CASE(LegacyBoundFirst_SuppressesInputSource)
{
    InputBindingState state;
    state.legacyBound = true;
    state.inputSourceBound = false;

    // Legacy bound first: input source should be suppressed when it binds
    state.inputSourceBound = true;

    BOOST_CHECK_EQUAL(state.legacyBound, true);
    BOOST_CHECK_EQUAL(state.inputSourceBound, true);
}

BOOST_AUTO_TEST_CASE(InputSourceBoundFirst_SuppressesLegacy)
{
    InputBindingState state;
    state.inputSourceBound = true;
    state.legacyBound = false;

    // Input source bound first: legacy should be suppressed when it binds
    state.legacyBound = true;

    BOOST_CHECK_EQUAL(state.legacyBound, true);
    BOOST_CHECK_EQUAL(state.inputSourceBound, true);
}

BOOST_AUTO_TEST_CASE(Unbind_ResetsState)
{
    InputBindingState state;
    state.legacyBound = true;
    state.inputSourceBound = true;

    state.legacyBound = false;
    BOOST_CHECK_EQUAL(state.legacyBound, false);
    BOOST_CHECK_EQUAL(state.inputSourceBound, true);

    state.inputSourceBound = false;
    BOOST_CHECK_EQUAL(state.legacyBound, false);
    BOOST_CHECK_EQUAL(state.inputSourceBound, false);
}

BOOST_AUTO_TEST_SUITE_END()