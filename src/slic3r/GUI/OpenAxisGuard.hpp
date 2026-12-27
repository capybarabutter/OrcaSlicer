#pragma once
#include <boost/log/trivial.hpp>
#include <exception>

namespace Slic3r::GUI {
// Navigation is optional: an exception in it must not reach the application, which would close.
// Logs the exception and returns false if the call threw.
template<class Function> bool openaxis_guarded(const char *what, const Function &function)
{
    try {
        function();
        return true;
    } catch (const std::exception &e) {
        BOOST_LOG_TRIVIAL(error) << "OpenAxis " << what << ": " << e.what();
    } catch (...) {
        BOOST_LOG_TRIVIAL(error) << "OpenAxis " << what << ": unknown exception";
    }
    return false;
}
} // namespace Slic3r::GUI
