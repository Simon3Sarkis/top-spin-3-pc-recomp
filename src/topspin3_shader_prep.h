// topspin3 - every shader and pipeline built ahead of its first draw (see topspin3_shader_prep.cpp).

#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace rex {
class Runtime;
}

namespace ts3 {

// Rebuilds the recipe's shaders the cache lacks from the player's game files and adds its pipeline
// descriptions, so the GPU code builds them all at load. Call before the cache is loaded
// (OnPreLaunchModule).
void PrepareShaders(rex::Runtime* runtime, const std::filesystem::path& cache_root);

// The setup window's marker: written when "prepare every shader" has run for this recipe, so a
// later setup (or a new version with more shaders) knows whether to prepare again.
bool ShadersPrepared(const std::filesystem::path& cache_root);
void MarkShadersPrepared(const std::filesystem::path& cache_root);

// One stored file of a game archive ("game:\\Core.arc"), by the offset of its PAM block, read through
// the game's file system (a folder or the disc image). False if it isn't a PAM block.
bool ReadArchiveBlock(rex::Runtime* runtime, const char* path, uint64_t offset, std::vector<uint8_t>& out);

}  // namespace ts3
