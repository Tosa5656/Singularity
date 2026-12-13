#pragma once

#include "graphics/window.h"
#include "graphics/vertices.h"
#include "graphics/texture.h"
#include "graphics/rendertarget.h"
#include "graphics/light.h"
#include "graphics/mesh_data.h"
#include "graphics/scene_render.h"

#ifdef SINGULARITY_ENABLE_OPENGL
#include "graphics/opengl/opengl.h"
#endif

#ifdef SINGULARITY_ENABLE_VULKAN
#include "graphics/vulkan/vulkan.h"
#endif

#include "scene/gameobject.h"
#include "scene/scene.h"

#include "components/component.h"
#include "components/transform.h"
#include "components/camera.h"
#include "components/light.h"
#include "components/material.h"
#include "components/mesh.h"
#include "components/meshrenderer.h"
#include "components/audiosource.h"
#include "components/audiolistener.h"

#include "reflection/type_id.h"
#include "reflection/property.h"
#include "reflection/type_info.h"
#include "reflection/registration.h"

#include "serialization/json.h"
#include "serialization/value.h"
#include "serialization/scene_serializer.h"

#ifdef SINGULARITY_ENABLE_DEBUG
#include "debug/debug.h"
#endif

#include "utils/input.h"
#include "utils/resources.h"

#include "core/time.h"
#include "core/engine_loop.h"
#include "core/application.h"
#include "core/id.h"
#include "core/result.h"

#include "audio/audio.h"
#include "audio/audio_clip.h"