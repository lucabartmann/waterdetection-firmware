#pragma once

#include <cstdio>

#include "app/names.h"
#include "ports/ports.h"

namespace wd {

// Notifier that only writes to the log. MQTT and ntfy notifiers join it later.
class LogNotifier : public INotifier {
public:
    explicit LogNotifier(ILog& log) : log_(log) {}
    void notify(Event event) override { log_.line(toString(event)); }
    void audit(AuditEvent event, const char* detail) override {
        char buf[96];
        std::snprintf(buf, sizeof buf, "audit: %s %s", toString(event), detail);
        log_.line(buf);
    }

private:
    ILog& log_;
};

}  // namespace wd
