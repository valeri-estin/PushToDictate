#pragma once
#include "platform/interfaces/desktop.h"
#include <string>

namespace ptd::windows {
class Autostart final : public IAutostart {
  public:
    Autostart();
    Autostart(std::wstring key, const QString &executable);
    bool enabled() const override;
    bool update(bool enable, QString &error) override;

  private:
    std::wstring key_, command_;
};
} // namespace ptd::windows
