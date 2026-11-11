#pragma once

#include <cstddef>

#include "ports/ports.h"

namespace wd {

// Fan-out to a fixed set of notifiers (log, ntfy, ...). Fixed capacity keeps it heap-free.
class CompositeNotifier : public INotifier {
public:
    static constexpr size_t kMax = 4;

    bool add(INotifier& notifier) {
        if (count_ >= kMax) {
            return false;
        }
        items_[count_++] = &notifier;
        return true;
    }

    void notify(Event event) override {
        for (size_t i = 0; i < count_; ++i) {
            items_[i]->notify(event);
        }
    }

    void audit(AuditEvent event, const char* detail) override {
        for (size_t i = 0; i < count_; ++i) {
            items_[i]->audit(event, detail);
        }
    }

private:
    INotifier* items_[kMax]{};
    size_t count_{0};
};

}  // namespace wd
