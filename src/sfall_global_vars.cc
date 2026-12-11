#include "sfall_global_vars.h"

#include <SDL_endian.h>

#include <cstdint>
#include <cstring>
#include <unordered_map>

namespace fallout {

struct SfallGlobalVarsState {
    std::unordered_map<uint64_t, int> vars;
};

#pragma pack(push)
#pragma pack(8)

// Matches Sfall's `GlobalVar` to maintain binary compatibility.
struct GlobalVarEntry {
    uint64_t key;
    int32_t value;
    int32_t unused;
};

#pragma pack(pop)

static_assert(sizeof(GlobalVarEntry) == 16);
constexpr uint32_t kMaxGlobalVars = 1 << 20;

static bool sfall_gl_vars_store(uint64_t key, int value);
static bool sfall_gl_vars_fetch(uint64_t key, int& value);

static SfallGlobalVarsState* sfall_gl_vars_state = nullptr;

bool sfall_gl_vars_init()
{
    sfall_gl_vars_state = new (std::nothrow) SfallGlobalVarsState();
    if (sfall_gl_vars_state == nullptr) {
        return false;
    }

    return true;
}

void sfall_gl_vars_reset()
{
    sfall_gl_vars_state->vars.clear();
}

void sfall_gl_vars_exit()
{
    if (sfall_gl_vars_state != nullptr) {
        delete sfall_gl_vars_state;
        sfall_gl_vars_state = nullptr;
    }
}

bool sfall_gl_vars_save(File* stream)
{
    if (sfall_gl_vars_state->vars.size() > kMaxGlobalVars) {
        return false;
    }
    uint32_t count = SDL_SwapLE32(static_cast<uint32_t>(sfall_gl_vars_state->vars.size()));
    if (fileWrite(&count, sizeof(count), 1, stream) != 1) {
        return false;
    }

    GlobalVarEntry entry = { 0 };
    for (auto& pair : sfall_gl_vars_state->vars) {
        entry.key = SDL_SwapLE64(pair.first);
        entry.value = static_cast<int32_t>(SDL_SwapLE32(static_cast<uint32_t>(pair.second)));

        if (fileWrite(&entry, sizeof(entry), 1, stream) != 1) {
            return false;
        }
    }

    return true;
}

bool sfall_gl_vars_load(File* stream)
{
    uint32_t count;
    if (fileRead(&count, sizeof(count), 1, stream) != 1) {
        return false;
    }
    count = SDL_SwapLE32(count);
    long pos = fileTell(stream);
    long remaining = xfileGetSize(stream) - pos;
    if (pos < 0 || remaining < 0 || count > kMaxGlobalVars
        || count > static_cast<unsigned long>(remaining) / sizeof(GlobalVarEntry)) {
        return false;
    }

    std::unordered_map<uint64_t, int> vars;
    vars.reserve(count);
    for (uint32_t index = 0; index < count; index++) {
        GlobalVarEntry entry;
        if (fileRead(&entry, sizeof(entry), 1, stream) != 1) {
            return false;
        }
        vars[SDL_SwapLE64(entry.key)] = static_cast<int32_t>(SDL_SwapLE32(static_cast<uint32_t>(entry.value)));
    }
    for (const auto& [key, value] : vars) {
        sfall_gl_vars_state->vars[key] = value;
    }
    return true;
}

bool sfall_gl_vars_store(const char* key, int value)
{
    if (strlen(key) != 8) {
        return false;
    }

    uint64_t numericKey;
    memcpy(&numericKey, key, sizeof(numericKey));
    numericKey = SDL_SwapLE64(numericKey);
    return sfall_gl_vars_store(numericKey, value);
}

bool sfall_gl_vars_store(int key, int value)
{
    return sfall_gl_vars_store(static_cast<uint64_t>(key), value);
}

bool sfall_gl_vars_fetch(const char* key, int& value)
{
    if (strlen(key) != 8) {
        return false;
    }

    uint64_t numericKey;
    memcpy(&numericKey, key, sizeof(numericKey));
    numericKey = SDL_SwapLE64(numericKey);
    return sfall_gl_vars_fetch(numericKey, value);
}

bool sfall_gl_vars_fetch(int key, int& value)
{
    return sfall_gl_vars_fetch(static_cast<uint64_t>(key), value);
}

static bool sfall_gl_vars_store(uint64_t key, int value)
{
    auto it = sfall_gl_vars_state->vars.find(key);
    if (it == sfall_gl_vars_state->vars.end()) {
        sfall_gl_vars_state->vars.emplace(key, value);
    } else {
        if (value == 0) {
            sfall_gl_vars_state->vars.erase(it);
        } else {
            it->second = value;
        }
    }

    return true;
}

static bool sfall_gl_vars_fetch(uint64_t key, int& value)
{
    auto it = sfall_gl_vars_state->vars.find(key);
    if (it == sfall_gl_vars_state->vars.end()) {
        return false;
    }

    value = it->second;

    return true;
}

} // namespace fallout
