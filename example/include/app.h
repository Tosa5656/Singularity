#pragma once

#include <cstdint>
#include <string>

#include <singularity/singularity.h>

using namespace Singularity;
using namespace Singularity::Input;
using namespace Singularity::Utils;

class AppController final : public Components::Component
{
public:
    AppController(Application& application, Window& window)
        : m_application(application), m_window(window) {}

    void Update(float) override
    {
        const Time& time = m_application.GetTime();

        m_logTimer += time.GetUnscaledDeltaTime();
        m_steps += time.GetFixedStepCount();

        if (m_logTimer >= 1.0f)
        {
            Utils::Logger::LogInfo("Example", "fixed steps/s: " + std::to_string(m_steps));
            m_logTimer = 0.0f;
            m_steps = 0;
        }

        Input::InputManager* input = m_window.GetInputManager();

        if (input->IsPressed(KeyCode::P))
            m_application.GetLoop().SetPaused(!time.IsPaused());

        if (input->IsPressed(KeyCode::LeftBracket))
            m_application.GetLoop().SetTimeScale(time.GetTimeScale() - 0.1f);

        if (input->IsPressed(KeyCode::RightBracket))
            m_application.GetLoop().SetTimeScale(time.GetTimeScale() + 0.1f);

        if (input->IsPressed(KeyCode::E))
            Logger::LogError("Example Game", "Test critical error", LoggerErrorType::Critical);

#ifdef SINGULARITY_ENABLE_DEBUG
        if (input->IsPressed(KeyCode::W))
            m_window.GetDebug()->SetWireframe(!m_window.GetPipeline()->IsWireframe());
#endif
    }
private:
    Application& m_application;
    Window& m_window;
    float m_logTimer = 0.0f;
    uint32_t m_steps = 0;
};