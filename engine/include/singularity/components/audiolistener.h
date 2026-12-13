#pragma once

#include <singularitylib_export.h>

#include <singularity/reflection/registration.h>

#include "component.h"

namespace Singularity
{
    namespace Components
    {
        class SINGULARITY_EXPORT AudioListener : public Component
        {
        public:
            AudioListener();
            ~AudioListener() override;

            AudioListener(const AudioListener&) = delete;
            AudioListener& operator=(const AudioListener&) = delete;

            void Update(float deltaTime) override;
            void OnEnable() override;
            void OnDisable() override;

            SINGULARITY_DECLARE_COMPONENT(AudioListener, "Singularity.Components.AudioListener")
        private:
            static AudioListener* s_active;
        };
    }
}