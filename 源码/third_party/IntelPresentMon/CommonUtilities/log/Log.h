#pragma once
// Local stand-in for PresentMon's logger: PresentData only needs these names to exist.
#include <format>
#include <string>
namespace pmon::util::log {
enum class Level { None, Error, Warning, Info, Performance, Debug, Verbose };
struct GlobalPolicy {
    static GlobalPolicy& Get() { static GlobalPolicy p; return p; }
    Level GetLogLevel() const { return Level::None; }
};
struct Sink {
    template <class... A> Sink& note(A&&...) { return *this; }
    template <class... A> Sink& hr(A&&...) { return *this; }
    template <class... A> Sink& pmwatch(A&&...) { return *this; }
    template <class... A> Sink& watch(A&&...) { return *this; }
    template <class... A> Sink& diag(A&&...) { return *this; }
    template <class... A> Sink& every(A&&...) { return *this; }
    explicit operator bool() const { return true; }
};
}
namespace pmon::util { inline std::string ReportException() { return {}; } }
namespace pmon::util::str { inline std::string ToNarrow(const std::wstring&) { return {}; } }
#define pmlog_(...) pmon::util::log::Sink{}
#define pmlog_error(...) pmon::util::log::Sink{}
#define pmlog_warn(...) pmon::util::log::Sink{}
#define pmlog_info(...) pmon::util::log::Sink{}
#define pmlog_dbg(...) pmon::util::log::Sink{}
#define pmlog_perf(...) pmon::util::log::Sink{}
#define pmlog_verb(...) [](auto&&...) { return pmon::util::log::Sink{}; }
#define pmwatch(x) watch(x)
