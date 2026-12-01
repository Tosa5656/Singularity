#pragma once

#include "graphics/window.h"
#include "graphics/vertices.h"
#include "graphics/texture.h"

#ifdef SINGULARITY_ENABLE_OPENGL
#include "graphics/opengl/opengl.h"
#endif

#ifdef SINGULARITY_ENABLE_VULKAN
#include "graphics/vulkan/vulkan.h"
#endif