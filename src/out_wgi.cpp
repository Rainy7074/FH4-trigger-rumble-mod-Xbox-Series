#include "proxy.h"

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Gaming.Input.h>

#include <atomic>
#include <vector>

using namespace winrt;
using namespace winrt::Windows::Gaming::Input;

namespace {

class WgiOut final : public IRumbleOut {
public:
    const char* Name() const override { return "Windows.Gaming.Input"; }

    bool Init() override {
        try {
            m_add = Gamepad::GamepadAdded([](auto&&, auto&&) {});
            m_rem = Gamepad::GamepadRemoved([](auto&&, auto&&) {});
        } catch (...) {
            return false;
        }
        return true;
    }

    void Shutdown() override {
        try {
            GamepadVibration off{};
            for (auto& p : m_pads) p.Vibration(off);
        } catch (...) {}
        try {
            Gamepad::GamepadAdded(m_add);
            Gamepad::GamepadRemoved(m_rem);
        } catch (...) {}
        m_pads.clear();
        m_count.store(0);
    }

    void Poll() override {
        try {
            auto v = Gamepad::Gamepads();
            if (v.Size() != m_pads.size()) {
                m_pads.clear();
                for (uint32_t i = 0; i < v.Size(); ++i) m_pads.push_back(v.GetAt(i));
                m_count.store((int)m_pads.size());
            }
        } catch (...) {}
    }

    int DeviceCount() const override { return m_count.load(std::memory_order_relaxed); }

    bool Send(int padIndex, float lo, float hi, float lt, float rt) override {
        size_t idx;
        if (g_cfg.forcePadIndex >= 0)   idx = (size_t)g_cfg.forcePadIndex;
        else if (m_pads.size() == 1)    idx = 0;
        else                            idx = (size_t)padIndex;
        if (idx >= m_pads.size()) return false;

        GamepadVibration gv{};
        gv.LeftMotor    = lo;
        gv.RightMotor   = hi;
        gv.LeftTrigger  = lt;
        gv.RightTrigger = rt;
        try {
            m_pads[idx].Vibration(gv);
            return true;
        } catch (...) {
            m_pads.clear();
            m_count.store(0);
            return false;
        }
    }

private:
    std::vector<Gamepad> m_pads;
    event_token          m_add{}, m_rem{};
    std::atomic<int>     m_count{ 0 };
    bool                 m_warned = false;
};

} // namespace

IRumbleOut* CreateWgiOut() { return new WgiOut(); }
