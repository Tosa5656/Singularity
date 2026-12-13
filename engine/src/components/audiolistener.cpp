#include "singularity/components/audiolistener.h"

#include <glm/glm.hpp>

#include "singularity/audio/audio.h"
#include "singularity/components/transform.h"
#include "singularity/scene/gameobject.h"
#include "singularity/utils/logger.h"

namespace Singularity
{
    namespace Components
    {
        AudioListener* AudioListener::s_active = nullptr;

        AudioListener::AudioListener() = default;

        AudioListener::~AudioListener()
        {
            if (s_active == this)
                s_active = nullptr;
        }

        void AudioListener::Update(float)
        {
            if (s_active != this)
            {
                if (s_active)
                    return;

                s_active = this;
            }

            if (!m_gameObject)
                return;

            Audio::AudioContext* context = Audio::AudioContext::GetPrimary();
            if (!context)
                return;

            const Transform* transform = m_gameObject->GetTransform();
            if (!transform)
                return;

            if (!context->MakeContextCurrent())
                return;

            const glm::vec3 position = transform->GetWorldPosition();
            const glm::vec3 forward = transform->GetForward();
            const glm::vec3 up = transform->GetUp();
            const ALfloat listenerPosition[3] = { position.x, position.y, position.z };
            const ALfloat listenerForward[3] = { forward.x, forward.y, forward.z };
            const ALfloat listenerUp[3] = { up.x, up.y, up.z };
            context->SetListener(listenerPosition, listenerForward, listenerUp);
        }

        void AudioListener::OnEnable()
        {
            if (s_active && s_active != this)
            {
                Utils::Logger::LogWarning("Audio",
                    "Multiple audio listeners are active; only the first one is used");
                return;
            }

            s_active = this;
        }

        void AudioListener::OnDisable()
        {
            if (s_active == this)
                s_active = nullptr;
        }

        SINGULARITY_REGISTER_COMPONENT(AudioListener, Component, Reflection::TypeFlags::None)
        {
            (void)info;
        }
    }
}