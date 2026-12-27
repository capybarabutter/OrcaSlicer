#pragma once
#include <boost/log/trivial.hpp>
#include <exception>
#include <set>
#include <string>

namespace Slic3r::GUI {
// Logs each message once: a lasting error would otherwise add a line for every frame. UI thread only.
inline void openaxis_log_error(const char *what, const char *message)
{
    static std::set<std::string> logged;
    const std::string line = std::string("OpenAxis ") + what + ": " + message;
    if (logged.insert(line).second)
        BOOST_LOG_TRIVIAL(error) << line << " (logged once)";
}

// Navigation is optional: an exception in it must not reach the application, which would close.
// Logs the exception and returns false if the call threw.
template<class Function> bool openaxis_guarded(const char *what, const Function &function)
{
    try {
        function();
        return true;
    } catch (const std::exception &e) {
        openaxis_log_error(what, e.what());
    } catch (...) {
        openaxis_log_error(what, "unknown exception");
    }
    return false;
}
} // namespace Slic3r::GUI
