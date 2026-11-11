#pragma once

#include "app/names.h"
#include "ports/ports.h"

namespace wd {

// Notifier that only writes to the log. MQTT and ntfy notifiers join it later.
class LogNotifier : public INotifier {
public:
    explicit LogNotifier(ILog& log) : log_(log) {}
    void notify(Event event) override { log_.line(toString(event)); }

private:
    ILog& log_;
};

}  // namespace wd
