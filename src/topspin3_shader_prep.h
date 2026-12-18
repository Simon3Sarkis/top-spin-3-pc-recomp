// topspin3 - every shader and pipeline built ahead of its first draw (see topspin3_shader_prep.cpp).

#pragma once

#include <filesystem>

namespace rex {
class Runtime;
}

namespace ts3 {

// Adds the recipe's pipeline descriptions to the shader cache, so the GPU code loads them as
// "waiting for their shaders". Call before the cache is loaded (OnPreLaunchModule).
void PreparePipelineRecipe(rex::Runtime* runtime, const std::filesystem::path& cache_root);

}  // namespace ts3
