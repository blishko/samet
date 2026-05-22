#ifndef SAMET_TRACING_HPP
#define SAMET_TRACING_HPP

#include <string_view>

namespace samet::tracing {

#ifdef TRACING_ENABLED
  #define TRACE(tag, msg) \
    do { if (samet::tracing::is_trace_enabled(tag)) { samet::tracing::trace(tag, msg); } } while (0)
#else
  #define TRACE(tag, code) do {} while (0)
#endif

bool is_trace_enabled(std::string_view tag);

void enable_trace(std::string_view tag);

void trace(std::string_view tag, std::string_view msg);

} // namespace samet::tracing

#endif //SAMET_TRACING_HPP
