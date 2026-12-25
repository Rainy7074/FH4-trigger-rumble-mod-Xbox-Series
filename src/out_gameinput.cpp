#include "proxy.h"
#include "thirdparty/GameInput_v0.h"

#include <atomic>

namespace {

typedef HRESULT (STDAPICALLTYPE* PFN_GameInputCreate)(IGameInput**);

class GameInputOut final : public IRumbleOut {
public:
    const char* Name() const override { return "GameInput"; }

    bool Init() override {
        m_mod = LoadLibraryW(L"GameInput.dll");
        if (!m_mod) return false;
        auto create = (PFN_GameInputCreate)GetProcAddress(m_mod, "GameInputCreate");
        if (!create) return false;
        HRESULT hr = create(&m_gi);
        if (FAILED(hr) || !m_gi) {
            m_gi = nullptr;
            return false;
        }
        return true;
    }

    void Shutdown() override {
        Release();
        if (m_gi) { m_gi->Release(); m_gi = nullptr; }
        m_mod = nullptr;
    }

    void Poll() override {
        if (!m_gi) return;
        IGameInputReading* reading = nullptr;
        HRESULT hr = m_gi->GetCurrentReading(GameInputKindGamepad, nullptr, &reading);
        if (FAILED(hr) || !reading) {
            if (m_dev) { Release(); m_count.store(0); }
            return;
        }
        IGameInputDevice* dev = nullptr;
        reading->GetDevice(&dev);
        reading->Release();
        if (!dev) return;

        if (dev != m_dev) {
            Release();
            m_dev = dev;
            m_count.store(1);
        } else {
            dev->Release();
        }
    }

    int DeviceCount() const override { return m_count.load(std::memory_order_relaxed); }

    bool Send(int, float lo, float hi, float lt, float rt) override {
        if (!m_dev) return false;
        GameInputRumbleParams p{};
        p.lowFrequency  = lo;
        p.highFrequency = hi;
        p.leftTrigger   = lt;
        p.rightTrigger  = rt;
        m_dev->SetRumbleState(&p);
        return true;
    }

private:
    void Release() {
        if (m_dev) { m_dev->Release(); m_dev = nullptr; }
    }

    HMODULE            m_mod = nullptr;
    IGameInput*        m_gi  = nullptr;
    IGameInputDevice*  m_dev = nullptr;
    std::atomic<int>   m_count{ 0 };
};

} // namespace

IRumbleOut* CreateGameInputOut() { return new GameInputOut(); }
