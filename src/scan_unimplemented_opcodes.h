#include "config.h"
#include "db.h"
#include "dfile.h"
#include "dictionary.h"
#include "interpreter.h"
#include "platform_compat.h"
#include "scan_unimplemented.h"
#include "scan_unimplemented_settings.h"
#include "scan_unimplemented_sfall.h"
#include "scan_unimplemented_utils.h"
#include "settings.h"
#include "sfall_config.h"
#include "sfall_global_script_list.h"
#include "sfall_global_scripts.h"
#include "sfall_memory_map.h"
#include "sfall_metarules.h"
#include "sfall_sound_alternative.h"
#include "sfall_stubs.h"
#include "xfile.h"
#include <algorithm>
#include <climits>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <stdio.h>
#include <string.h>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <vector>

std::map<fallout::opcode_t, std::set<std::string>> unknown_opcodes;
std::map<std::string, std::set<std::string>> sus_strings;
std::map<int, std::set<std::string>> unknown_hooks;
std::map<fallout::opcode_t, std::map<std::string, std::set<std::string>>> offset_requests;
// Registered but doing nothing yet (sfall_stubs.h).
std::map<fallout::opcode_t, std::set<std::string>> stub_opcodes;
std::map<std::string, std::set<std::string>> stub_metarules;
// Settings asking for what Fallout 2 Dualscreen lacks: "<file> [<section>] <key>=<value>" -> why.
std::map<std::string, std::string> setting_gaps;
// Loose sound files in a format sfall's AllowDShowSound plays and the game
// can't decode (sfall_sound_alternative.h).
std::set<std::string> unplayable_sounds;

void note_sound_file(const std::string& path)
{
    int format = fallout::sfallSoundFormatOf(path.c_str());
    if (format != 0 && (format & fallout::SFALL_SOUND_FORMAT_PLAYABLE) == 0) {
        unplayable_sounds.insert(path);
    }
}
// register_hook / register_hook_proc whose hook id isn't a literal: the files.
std::set<std::string> dynamic_hooks;
std::set<std::string> standalone_hooks;
bool scan_allows_unsafe_scripting = false;
constexpr long kMaxScannedScriptSize = 16 * 1024 * 1024;

void scan_load_scripting_settings(fallout::Config& config)
{
    int enabled = 0;
    fallout::configGetInt(&config, "Debugging", "AllowUnsafeScripting", &enabled);
    scan_allows_unsafe_scripting = enabled != 0;
}
// What the scan couldn't read: a report with errors can't say everything is ok.
std::vector<std::string> scan_errors;

void scan_error(const std::string& message)
{
    scanPrintf("ERROR: %s\n", message.c_str());
    scan_errors.push_back(message);
}

// Records the settings of [config] (read from [fileName]) Fallout 2 Dualscreen lacks.
// The ddraw.ini being checked, for keys that depend on other keys.
const ConfigMap* scanned_settings = nullptr;

const char* scanned_setting_value(const char* section, const char* key)
{
    if (scanned_settings == nullptr) {
        return nullptr;
    }
    auto sectionIt = scanned_settings->find(section);
    if (sectionIt == scanned_settings->end()) {
        return nullptr;
    }
    auto keyIt = sectionIt->second.find(key);
    return keyIt != sectionIt->second.end() ? keyIt->second.c_str() : nullptr;
}

// Records the settings of [config] (read from [fileName]) under which sfall
// would behave differently from Fallout 2 Dualscreen: the keys it sets, and the keys it
// leaves to sfall's own value.
void scan_settings(fallout::Config& config, const std::string& fileName)
{
    ConfigMap settingsMap = config_to_maps(config);
    scanned_settings = &settingsMap;

    int rowsLength;
    const fallout::ScanSettingRow* rows = fallout::scanSettingRows(&rowsLength);
    for (const auto& [section, entries] : settingsMap) {
        for (const auto& [key, value] : entries) {
            if (!fallout::scanSettingIsGap(fileName.c_str(), section.c_str(), key.c_str(), value.c_str(), scanned_setting_value)) {
                continue;
            }
            bool known = std::any_of(rows, rows + rowsLength, [&](const fallout::ScanSettingRow& row) {
                return fallout::compat_stricmp(row.section, section.c_str()) == 0 && fallout::compat_stricmp(row.key, key.c_str()) == 0;
            });
            setting_gaps[fileName + " [" + section + "] " + key + "=" + value] = known ? "missing" : "not an sfall 4.5.1 setting";
        }
    }

    for (int index = 0; index < rowsLength; index++) {
        const fallout::ScanSettingRow& row = rows[index];
        if (row.status != fallout::ScanSettingStatus::Missing || scanned_setting_value(row.section, row.key) != nullptr) {
            continue;
        }
        if (fallout::scanSettingIsGap(fileName.c_str(), row.section, row.key, nullptr, scanned_setting_value)) {
            std::string sfallValue = strcmp(row.sfallAbsent, "always") == 0 ? "always on" : row.sfallAbsent;
            setting_gaps[fileName + " [" + row.section + "] " + row.key + " not set"] = "missing; sfall's own value " + sfallValue;
        }
    }

    // sfall would play these in place of their ACMs; the game plays the ACM.
    const char* dshowSound = scanned_setting_value("Sound", "AllowDShowSound");
    if (dshowSound != nullptr && atoi(dshowSound) != 0 && !unplayable_sounds.empty()) {
        std::string files;
        int listed = 0;
        for (const auto& path : unplayable_sounds) {
            if (listed++ == 3) {
                files += ", ...";
                break;
            }
            files += (listed > 1 ? ", " : "") + path;
        }
        setting_gaps[fileName + " [Sound] AllowDShowSound=" + dshowSound] = "Fallout 2 Dualscreen can't play " + std::to_string(unplayable_sounds.size()) + " wma file(s): " + files;
    }

    scanned_settings = nullptr;
}

int checked_files = 0;

// right now registered hooks aren't all implemented, so this is a shortcut to list
// hooks that are implemented
bool is_implemented_hook(int hookId)
{
    switch (hookId) {
    case 0: // HOOK_TOHIT
    case 1: // HOOK_AFTERHITROLL
    case 2: // HOOK_CALCAPCOST
    case 4: // HOOK_DEATHANIM2
    case 5: // HOOK_COMBATDAMAGE
    case 6: // HOOK_ONDEATH
    case 8: // HOOK_USEOBJON
    case 9: // HOOK_REMOVEINVENOBJ
    case 10: // HOOK_BARTERPRICE
    case 11: // HOOK_MOVECOST
    case 16: // HOOK_ITEMDAMAGE
    case 17: // HOOK_AMMOCOST
    case 18: // HOOK_USEOBJ
    case 19: // HOOK_KEYPRESS
    case 20: // HOOK_MOUSECLICK
    case 21: // HOOK_USESKILL
    case 22: // HOOK_STEAL
    case 23: // HOOK_WITHINPERCEPTION
    case 24: // HOOK_INVENTORYMOVE
    case 25: // HOOK_INVENWIELD
    case 26: // HOOK_ADJUSTFID
    case 27: // HOOK_COMBATTURN
    case 29: // HOOK_SETGLOBALVAR
    case 30: // HOOK_RESTTIMER
    case 31: // HOOK_GAMEMODECHANGE
    case 32: // HOOK_USEANIMOBJ
    case 33: // HOOK_EXPLOSIVETIMER
    case 34: // HOOK_DESCRIPTIONOBJ
    case 35: // HOOK_USESKILLON
    case 36: // HOOK_ONEXPLOSION
    case 38: // HOOK_SETLIGHTING
    case 40: // HOOK_STDPROCEDURE
    case 41: // HOOK_STDPROCEDURE_END
    case 42: // HOOK_TARGETOBJECT
    case 43: // HOOK_ENCOUNTER
    case 45: // HOOK_ADJUSTRADS
    case 46: // HOOK_ROLLCHECK
    case 48: // HOOK_CANUSEWEAPON
        return true;
    default:
        return false;
    }
}

std::string get_hook_name(int hookId)
{
    static constexpr char const* hook_names[] = {
        "HOOK_TOHIT",
        "HOOK_AFTERHITROLL",
        "HOOK_CALCAPCOST",
        "HOOK_DEATHANIM1",
        "HOOK_DEATHANIM2",
        "HOOK_COMBATDAMAGE",
        "HOOK_ONDEATH",
        "HOOK_FINDTARGET",
        "HOOK_USEOBJON",
        "HOOK_REMOVEINVENOBJ",
        "HOOK_BARTERPRICE",
        "HOOK_MOVECOST",
        "HOOK_HEXMOVEBLOCKING",
        "HOOK_HEXAIBLOCKING",
        "HOOK_HEXSHOOTBLOCKING",
        "HOOK_HEXSIGHTBLOCKING",
        "HOOK_ITEMDAMAGE",
        "HOOK_AMMOCOST",
        "HOOK_USEOBJ",
        "HOOK_KEYPRESS",
        "HOOK_MOUSECLICK",
        "HOOK_USESKILL",
        "HOOK_STEAL",
        "HOOK_WITHINPERCEPTION",
        "HOOK_INVENTORYMOVE",
        "HOOK_INVENWIELD",
        "HOOK_ADJUSTFID",
        "HOOK_COMBATTURN",
        "HOOK_CARTRAVEL",
        "HOOK_SETGLOBALVAR",
        "HOOK_RESTTIMER",
        "HOOK_GAMEMODECHANGE",
        "HOOK_USEANIMOBJ",
        "HOOK_EXPLOSIVETIMER",
        "HOOK_DESCRIPTIONOBJ",
        "HOOK_USESKILLON",
        "HOOK_ONEXPLOSION",
        "HOOK_SUBCOMBATDAMAGE",
        "HOOK_SETLIGHTING",
        "HOOK_SNEAK",
        "HOOK_STDPROCEDURE",
        "HOOK_STDPROCEDURE_END",
        "HOOK_TARGETOBJECT",
        "HOOK_ENCOUNTER",
        "HOOK_ADJUSTPOISON",
        "HOOK_ADJUSTRADS",
        "HOOK_ROLLCHECK",
        "HOOK_BESTWEAPON",
        "HOOK_CANUSEWEAPON",
        // RESERVED 49 to 60
        nullptr, // 49
        nullptr, // 50
        nullptr, // 51
        nullptr, // 52
        nullptr, // 53
        nullptr, // 54
        nullptr, // 55
        nullptr, // 56
        nullptr, // 57
        nullptr, // 58
        nullptr, // 59
        nullptr, // 60
        "HOOK_BUILDSFXWEAPON",
        "HOOK_COUNT"
    };
    const size_t hook_names_count = sizeof(hook_names) / sizeof(hook_names[0]);
    if (hookId < 0 || hookId >= hook_names_count || hook_names[hookId] == nullptr) {
        return "Unknown hook";
    }
    return std::string(hook_names[hookId]);
}

int get_offset_request_argument_count(unsigned int opcodeIndex)
{
    switch (opcodeIndex) {
    case 0x156: // read_byte
    case 0x157: // read_short
    case 0x158: // read_int
    case 0x159: // read_string
    case 0x1d2: // call_offset_v0
        return 1;
    case 0x1cf: // write_byte
    case 0x1d0: // write_short
    case 0x1d1: // write_int
    case 0x1d3: // call_offset_v1
    case 0x21b: // write_string
        return 2;
    case 0x1d4: // call_offset_v2
        return 3;
    case 0x1d5: // call_offset_v3
        return 4;
    case 0x1d6: // call_offset_v4
        return 5;
    case 0x1d7: // call_offset_r0
        return 1;
    case 0x1d8: // call_offset_r1
        return 2;
    case 0x1d9: // call_offset_r2
        return 3;
    case 0x1da: // call_offset_r3
        return 4;
    case 0x1db: // call_offset_r4
        return 5;
    default:
        return 0;
    }
}

bool offset_request_returns_value(unsigned int opcodeIndex)
{
    switch (opcodeIndex) {
    case 0x156: // read_byte
    case 0x157: // read_short
    case 0x158: // read_int
    case 0x159: // read_string
    case 0x1d7: // call_offset_r0
    case 0x1d8: // call_offset_r1
    case 0x1d9: // call_offset_r2
    case 0x1da: // call_offset_r3
    case 0x1db: // call_offset_r4
        return true;
    default:
        return false;
    }
}

std::string offset_request_value_to_string(int value)
{
    return toHexString(static_cast<unsigned int>(value)) + " (" + std::to_string(value) + ")";
}

struct ScannedStackValue {
    bool isKnownInt = false;
    int value = 0;
};

ScannedStackValue unknownStackValue()
{
    return ScannedStackValue {};
}

ScannedStackValue knownIntStackValue(int value)
{
    ScannedStackValue stackValue;
    stackValue.isKnownInt = true;
    stackValue.value = value;
    return stackValue;
}

void pop_scanned_stack_values(std::vector<ScannedStackValue>& stack, int count)
{
    if (count <= 0) {
        return;
    }

    if (stack.size() < static_cast<size_t>(count)) {
        stack.clear();
        return;
    }

    stack.resize(stack.size() - static_cast<size_t>(count));
}

void push_unknown_stack_value(std::vector<ScannedStackValue>& stack)
{
    stack.push_back(unknownStackValue());
}

void simulate_unary_stack_operation(std::vector<ScannedStackValue>& stack, ScannedStackValue (*op)(ScannedStackValue))
{
    if (stack.empty()) {
        push_unknown_stack_value(stack);
        return;
    }

    auto value = stack.back();
    stack.pop_back();
    stack.push_back(op(value));
}

void simulate_binary_stack_operation(std::vector<ScannedStackValue>& stack, ScannedStackValue (*op)(ScannedStackValue, ScannedStackValue))
{
    if (stack.size() < 2) {
        stack.clear();
        push_unknown_stack_value(stack);
        return;
    }

    const auto right = stack.back();
    stack.pop_back();
    const auto left = stack.back();
    stack.pop_back();
    stack.push_back(op(left, right));
}

ScannedStackValue stack_add(ScannedStackValue left, ScannedStackValue right)
{
    if (left.isKnownInt && right.isKnownInt) {
        return knownIntStackValue(static_cast<int32_t>(static_cast<uint32_t>(left.value) + static_cast<uint32_t>(right.value)));
    }
    return unknownStackValue();
}

ScannedStackValue stack_subtract(ScannedStackValue left, ScannedStackValue right)
{
    if (left.isKnownInt && right.isKnownInt) {
        return knownIntStackValue(static_cast<int32_t>(static_cast<uint32_t>(left.value) - static_cast<uint32_t>(right.value)));
    }
    return unknownStackValue();
}

ScannedStackValue stack_multiply(ScannedStackValue left, ScannedStackValue right)
{
    if (left.isKnownInt && right.isKnownInt) {
        return knownIntStackValue(static_cast<int32_t>(static_cast<uint32_t>(left.value) * static_cast<uint32_t>(right.value)));
    }
    return unknownStackValue();
}

ScannedStackValue stack_divide(ScannedStackValue left, ScannedStackValue right)
{
    if (left.isKnownInt && right.isKnownInt && right.value != 0
        && (left.value != INT_MIN || right.value != -1)) {
        return knownIntStackValue(left.value / right.value);
    }
    return unknownStackValue();
}

ScannedStackValue stack_modulo(ScannedStackValue left, ScannedStackValue right)
{
    if (left.isKnownInt && right.isKnownInt && right.value != 0
        && (left.value != INT_MIN || right.value != -1)) {
        return knownIntStackValue(left.value % right.value);
    }
    return unknownStackValue();
}

ScannedStackValue stack_bitwise_and(ScannedStackValue left, ScannedStackValue right)
{
    if (left.isKnownInt && right.isKnownInt) {
        return knownIntStackValue(left.value & right.value);
    }
    return unknownStackValue();
}

ScannedStackValue stack_bitwise_or(ScannedStackValue left, ScannedStackValue right)
{
    if (left.isKnownInt && right.isKnownInt) {
        return knownIntStackValue(left.value | right.value);
    }
    return unknownStackValue();
}

ScannedStackValue stack_bitwise_xor(ScannedStackValue left, ScannedStackValue right)
{
    if (left.isKnownInt && right.isKnownInt) {
        return knownIntStackValue(left.value ^ right.value);
    }
    return unknownStackValue();
}

ScannedStackValue stack_negate(ScannedStackValue value)
{
    if (value.isKnownInt) {
        return knownIntStackValue(static_cast<int32_t>(0u - static_cast<uint32_t>(value.value)));
    }
    return unknownStackValue();
}

ScannedStackValue stack_bitwise_not(ScannedStackValue value)
{
    if (value.isKnownInt) {
        return knownIntStackValue(~value.value);
    }
    return unknownStackValue();
}

void simulate_scanned_stack_opcode(
    std::vector<ScannedStackValue>& stack,
    fallout::opcode_t opcode,
    unsigned char* data,
    size_t opcodePos)
{
    const unsigned int opcodeIndex = opcode & 0x3FF;

    const int offsetArgCount = get_offset_request_argument_count(opcodeIndex);
    if (offsetArgCount > 0) {
        pop_scanned_stack_values(stack, offsetArgCount);
        if (offset_request_returns_value(opcodeIndex)) {
            push_unknown_stack_value(stack);
        }
        return;
    }

    switch (opcode) {
    case VALUE_TYPE_INT:
        stack.push_back(knownIntStackValue(fallout::stackReadInt32(data, opcodePos + 2)));
        break;
    case VALUE_TYPE_FLOAT:
    case VALUE_TYPE_STRING:
    case VALUE_TYPE_DYNAMIC_STRING:
    case VALUE_TYPE_PTR:
        push_unknown_stack_value(stack);
        break;
    case fallout::OPCODE_FETCH:
    case fallout::OPCODE_FETCH_GLOBAL:
    case fallout::OPCODE_FETCH_EXTERNAL:
        pop_scanned_stack_values(stack, 1);
        push_unknown_stack_value(stack);
        break;
    case fallout::OPCODE_STORE:
    case fallout::OPCODE_STORE_GLOBAL:
    case fallout::OPCODE_STORE_EXTERNAL:
        pop_scanned_stack_values(stack, 2);
        break;
    case fallout::OPCODE_POP:
        pop_scanned_stack_values(stack, 1);
        break;
    case fallout::OPCODE_DUP:
        if (!stack.empty()) {
            stack.push_back(stack.back());
        }
        break;
    case fallout::OPCODE_SWAP:
        if (stack.size() >= 2) {
            std::iter_swap(stack.end() - 1, stack.end() - 2);
        } else {
            stack.clear();
        }
        break;
    case fallout::OPCODE_ADD:
        simulate_binary_stack_operation(stack, stack_add);
        break;
    case fallout::OPCODE_SUB:
        simulate_binary_stack_operation(stack, stack_subtract);
        break;
    case fallout::OPCODE_MUL:
        simulate_binary_stack_operation(stack, stack_multiply);
        break;
    case fallout::OPCODE_DIV:
        simulate_binary_stack_operation(stack, stack_divide);
        break;
    case fallout::OPCODE_MOD:
        simulate_binary_stack_operation(stack, stack_modulo);
        break;
    case fallout::OPCODE_BITWISE_AND:
        simulate_binary_stack_operation(stack, stack_bitwise_and);
        break;
    case fallout::OPCODE_BITWISE_OR:
        simulate_binary_stack_operation(stack, stack_bitwise_or);
        break;
    case fallout::OPCODE_BITWISE_XOR:
        simulate_binary_stack_operation(stack, stack_bitwise_xor);
        break;
    case fallout::OPCODE_BITWISE_NOT:
        simulate_unary_stack_operation(stack, stack_bitwise_not);
        break;
    case fallout::OPCODE_NEGATE:
        simulate_unary_stack_operation(stack, stack_negate);
        break;
    case fallout::OPCODE_EQUAL:
    case fallout::OPCODE_NOT_EQUAL:
    case fallout::OPCODE_LESS_THAN_EQUAL:
    case fallout::OPCODE_GREATER_THAN_EQUAL:
    case fallout::OPCODE_LESS_THAN:
    case fallout::OPCODE_GREATER_THAN:
    case fallout::OPCODE_AND:
    case fallout::OPCODE_OR:
        pop_scanned_stack_values(stack, 2);
        push_unknown_stack_value(stack);
        break;
    case fallout::OPCODE_NOT:
    case fallout::OPCODE_FLOOR:
        pop_scanned_stack_values(stack, 1);
        push_unknown_stack_value(stack);
        break;
    case fallout::OPCODE_CALL:
        pop_scanned_stack_values(stack, 1);
        push_unknown_stack_value(stack);
        break;
    case fallout::OPCODE_CALL_AT:
    case fallout::OPCODE_CALL_WHEN:
    case fallout::OPCODE_SPAWN:
    case fallout::OPCODE_FORK:
    case fallout::OPCODE_EXEC:
        stack.clear();
        break;
    default:
        break;
    }
}

void track_offset_request(std::string fName, fallout::opcode_t opcode, const std::vector<ScannedStackValue>& stack)
{
    const unsigned int opcodeIndex = opcode & 0x3FF;
    const int argCount = get_offset_request_argument_count(opcodeIndex);
    if (argCount == 0) {
        return;
    }

    std::string offset = "<dynamic>";
    if (stack.size() >= static_cast<size_t>(argCount)) {
        const auto& firstArg = stack[stack.size() - static_cast<size_t>(argCount)];
        if (firstArg.isKnownInt) {
            int memoryOpcode = 0x8000 | static_cast<int>(opcodeIndex);
            offset = offset_request_value_to_string(firstArg.value);
            if (fallout::sfallMemoryLookup(memoryOpcode, firstArg.value) != fallout::SfallMemory::None) {
                if (!fallout::sfallMemoryNeedsUnsafe(memoryOpcode) || scan_allows_unsafe_scripting) {
                    return;
                }
                offset += " (requires AllowUnsafeScripting)";
            }
        }
    }

    offset_requests[opcode][offset].insert(fName);
}

void check_int_data(
    std::string fName,
    unsigned char* data,
    size_t start_pos,
    size_t end_pos)
{
    size_t i = start_pos;
    std::vector<ScannedStackValue> stack;
    while (i + 2 <= end_pos) {
        const size_t opcodePos = i;
        auto opcode = fallout::stackReadInt16(data, i);
        if (!((opcode >> 8) & 0x80)) {
            char message[512];
            snprintf(message, sizeof(message), "Wrong opcode %x in file %s at pos=0x%lx", opcode, fName.c_str(), i);
            scan_error(message);
            return;
        };
        unsigned int opcodeIndex = opcode & 0x3FF;
        fallout::OpcodeHandler* handler = fallout::gInterpreterOpcodeHandlers[opcodeIndex];
        if (handler == NULL) {
            auto& set = unknown_opcodes[opcode];
            set.insert(fName);
        } else if (fallout::sfallOpcodeIsStub(opcode)) {
            stub_opcodes[opcode].insert(fName);
        };

        track_offset_request(fName, opcode, stack);

        if (opcodeIndex == 0x207) { // register_hook
            if (i - start_pos >= 6 && fallout::stackReadInt16(data, i - 6) == 0xC001) {
                auto hookId = fallout::stackReadInt32(data, i - 6 + 2);
                if (!is_implemented_hook(hookId)) {
                    unknown_hooks[hookId].insert(fName);
                }
            } else {
                dynamic_hooks.insert(fName);
            }
        } else if (opcodeIndex == 0x262 || opcodeIndex == 0x27d) { // register_hook_proc / register_hook_proc_spec
            if (
                i - start_pos >= 6 * 2 && fallout::stackReadInt16(data, i - 6) == 0xC001 && fallout::stackReadInt16(data, i - 6 * 2) == 0xC001) {
                auto hookId = fallout::stackReadInt32(data, i - 6 * 2 + 2);
                if (!is_implemented_hook(hookId)) {
                    unknown_hooks[hookId].insert(fName);
                }
            } else {
                dynamic_hooks.insert(fName);
            }
        }

        i += 2;

        if (opcodeIndex == (fallout::OPCODE_PUSH & 0x3FF)) {
            if (i + 4 > end_pos) {
                scan_error("Script ends inside a value: " + fName);
                return;
            }
            i += 4;
        }

        simulate_scanned_stack_opcode(stack, opcode, data, opcodePos);
        constexpr size_t kMaxTrackedStack = 4096;
        if (stack.size() > kMaxTrackedStack) {
            stack.clear();
        }
    }
    if (i != end_pos) {
        scan_error("Script ends inside an opcode: " + fName);
    }
}

void check_file_data(unsigned char* data, int fileSize, std::string fName)
{

    // Every offset read from the file is checked against its size: a damaged
    // script is a scan error, never a read past the end.
    auto notAScript = [&]() {
        scan_error("Not a valid script: " + fName);
    };
    if (fileSize < 46) {
        notAScript();
        return;
    }

    size_t errorsBefore = scan_errors.size();
    check_int_data(fName, data, 0, 0x2A);
    if (scan_errors.size() != errorsBefore) {
        return;
    }

    long long procedureCount = fallout::stackReadInt32(data, 42);
    long long identifiers_pos = 24 * procedureCount + 42 + 4;
    if (procedureCount < 0 || identifiers_pos + 4 > fileSize) {
        notAScript();
        return;
    }
    long long identifiersSize = fallout::stackReadInt32(data, static_cast<int>(identifiers_pos));
    long long static_strings_pos = identifiers_pos + identifiersSize + 4 + 4;
    if (identifiersSize < 0 || static_strings_pos + 4 > fileSize) {
        notAScript();
        return;
    }
    long long static_string_len = fallout::stackReadInt32(data, static_cast<int>(static_strings_pos));
    if (static_string_len == -1) {
        static_string_len = -4;
    } else if (static_string_len < 0) {
        notAScript();
        return;
    }
    if (static_strings_pos + 4 + static_string_len + 4 > fileSize) {
        notAScript();
        return;
    }
    if (static_string_len > 0) {
        auto pos = static_strings_pos + 4;
        auto end = pos + static_string_len;
        while (pos + 2 <= end) {
            auto length = fallout::stackReadInt16(data, static_cast<int>(pos));
            pos += 2;
            if (length == 0 || length > end - pos) {
                notAScript();
                return;
            }
            auto text = reinterpret_cast<const char*>(data + pos);
            size_t textLength = strnlen(text, length);
            if (textLength == length) {
                notAScript();
                return;
            }
            std::string_view scriptString(text, textLength);
            if (std::find(std::begin(sfall_metarules), std::end(sfall_metarules), scriptString) != std::end(sfall_metarules)) {
                if (std::none_of(fallout::kMetarules, fallout::kMetarules + fallout::kMetarulesCount,
                        [scriptString](const auto& rule) { return rule.name == scriptString; })) {
                    sus_strings[std::string(scriptString)].insert(fName);
                } else if (fallout::sfallMetaruleIsStub(text)) {
                    stub_metarules[std::string(scriptString)].insert(fName);
                }
            }
            pos += length;
        }
        if (pos != end) {
            notAScript();
            return;
        }
    }
    auto code_pos = static_strings_pos + 4 + static_string_len + 4;
    check_int_data(fName, data, static_cast<size_t>(code_pos), fileSize);

    checked_files++;
}
bool scan_is_standalone_hook(const std::string& path)
{
    size_t slash = path.find_last_of("/\\");
    std::string name = to_lower(path.substr(slash == std::string::npos ? 0 : slash + 1));
    return name.compare(0, 3, "hs_") == 0 && ends_with(name, ".int");
}

// [label] - how the report names the file (its path when empty).
void check_file(std::string path, std::string label = "")
{
    if (label.empty()) {
        label = path;
    }
    if (scan_is_standalone_hook(path)) {
        standalone_hooks.insert(label);
    }

    fallout::File* stream = fallout::fileOpen(path.c_str(), "rb", fallout::FileLookup::PhysicalOnly);
    if (stream == nullptr) {
        scan_error("Can't open " + label);
        return;
    }

    long size = fallout::xfileGetSize(stream);
    bool validSize = size >= 46 && size <= kMaxScannedScriptSize;
    std::vector<unsigned char> bytes(validSize ? size : 0);
    bool read = validSize && fallout::fileRead(bytes.data(), 1, bytes.size(), stream) == bytes.size();
    if (fallout::fileClose(stream) != 0 || !read) {
        scan_error("Can't read script " + label);
        return;
    }
    check_file_data(bytes.data(), static_cast<int>(bytes.size()), label);
}

void check_database(const std::string& path)
{
    scanPrintf("Checking database file: %s\n", path.c_str());
    auto* db = fallout::dbaseOpen(path.c_str());
    if (db == nullptr) {
        scan_error("Can't open or parse archive " + path);
        return;
    }

    int count = 0;
    for (int index = 0; index < db->entriesLength; index++) {
        const char* name = db->entries[index].path;
        if (!ends_with(name, ".int")) {
            continue;
        }
        std::string label = path + " -> " + name;
        if (scan_is_standalone_hook(name)) {
            standalone_hooks.insert(label);
        }
        long size = db->entries[index].uncompressedSize;
        if (size < 46 || size > kMaxScannedScriptSize) {
            scan_error("Invalid script size: " + label);
            continue;
        }
        fallout::DFile* stream = fallout::dfileOpen(db, name, "rb");
        if (stream == nullptr) {
            scan_error("Can't open " + label);
            continue;
        }

        std::vector<unsigned char> bytes(size);
        bool read = fallout::dfileRead(bytes.data(), 1, bytes.size(), stream) == bytes.size();
        if (fallout::dfileClose(stream) != 0 || !read) {
            scan_error("Can't read script " + label);
            continue;
        }
        check_file_data(bytes.data(), static_cast<int>(bytes.size()), label);
        count++;
    }
    scanPrintf("  - checked %d scripts in database file\n", count);
    fallout::dbaseClose(db);
}

void scan_in_folder(std::string dirPath)
{
    for (auto dirEntry : directory_iterator(dirPath)) {
        if (dirEntry.is_directory()) {
            scan_in_folder(dirEntry.path());
            continue;
        } else if (dirEntry.is_regular_file()) {
            std::string filePath = dirEntry.path();
            if (
                ends_with(filePath, ".int") || ends_with(filePath, ".int.expected")) {
                check_file(dirEntry.path());
            } else if (ends_with(filePath, ".dat")) {
                check_database(dirEntry.path());
            } else {
                note_sound_file(filePath);
            }
        } else {
            std::string skippedPath = dirEntry.path();
            scanPrintf("Skipping non-regular file: %s\n", skippedPath.c_str());
        }
    }
}

auto get_opcode_name(fallout::opcode_t opcode)
{
    auto sfallName = std::find_if(
        std::begin(opcodeInfoArray),
        std::end(opcodeInfoArray),
        [&opcode](const SfallOpcodeInfo& info) {
            return info.opcode == (opcode & 0x3FF);
        });

    if (sfallName != std::end(opcodeInfoArray)) {
        return sfallName->name;
    } else {
        return std::string("(check Opcodes.cpp)");
    }
}

void scanUnimplementedReset()
{
    unknown_opcodes.clear();
    sus_strings.clear();
    unknown_hooks.clear();
    offset_requests.clear();
    stub_opcodes.clear();
    stub_metarules.clear();
    setting_gaps.clear();
    unplayable_sounds.clear();
    dynamic_hooks.clear();
    standalone_hooks.clear();
    scan_allows_unsafe_scripting = false;
    scan_errors.clear();

    checked_files = 0;
}

// 4 when the scan couldn't read something, 3 when it found gaps, 0 otherwise.
int scanUnimplementedExitCode(int gaps)
{
    if (!scan_errors.empty()) {
        return kScanUnimplementedErrorsExitCode;
    }
    return gaps != 0 ? kScanUnimplementedGapsExitCode : 0;
}

// Prints what the scan found; returns the number of gaps (each unknown opcode,
// metarule, hook, memory offset use and stub counts once).
int scanUnimplementedReport()
{
    if (unknown_opcodes.size() == 0 && sus_strings.size() == 0 && unknown_hooks.size() == 0 && offset_requests.size() == 0 && stub_opcodes.size() == 0 && stub_metarules.size() == 0 && setting_gaps.size() == 0 && dynamic_hooks.size() == 0 && standalone_hooks.empty() && scan_errors.size() == 0) {
        scanPrintf("Everything is ok, all opcodes are known and no sus strings. Checked %i files\n", checked_files);
    } else {
        scanPrintf("\n\nChecked %i files and found those:\n", checked_files);
        // TODO: Sort
        for (auto iter : unknown_opcodes) {
            auto& opcode = iter.first;
            // https://github.com/sfall-team/sfall/blob/master/sfall/Modules/Scripting/Opcodes.cpp
            scanPrintf("OPCODE %s (0x%x - 0x%x - %i):\n",
                get_opcode_name(opcode).c_str(),
                opcode, opcode & 0x3FF, opcode & 0x3FF);
            for (auto fName : iter.second) {
                scanPrintf("  - %s\n", fName.c_str());
            }
        }
        for (auto iter : sus_strings) {
            scanPrintf("METARULE %s:\n", iter.first.c_str());
            for (auto fName : iter.second) {
                scanPrintf("  - %s\n", fName.c_str());
            }
        }
        for (const auto& [hookId, files] : unknown_hooks) {
            scanPrintf("HOOK %s (%i):\n",
                get_hook_name(hookId).c_str(),
                hookId);
            for (auto fName : files) {
                scanPrintf("  - %s\n", fName.c_str());
            }
        }
        for (const auto& [opcode, files] : stub_opcodes) {
            scanPrintf("STUB OPCODE %s (0x%x - 0x%x - %i):\n",
                get_opcode_name(opcode).c_str(),
                opcode, opcode & 0x3FF, opcode & 0x3FF);
            for (auto fName : files) {
                scanPrintf("  - %s\n", fName.c_str());
            }
        }
        for (const auto& [name, files] : stub_metarules) {
            scanPrintf("STUB METARULE %s:\n", name.c_str());
            for (auto fName : files) {
                scanPrintf("  - %s\n", fName.c_str());
            }
        }
        if (!dynamic_hooks.empty()) {
            scanPrintf("HOOK (dynamic id, can't tell which):\n");
            for (auto fName : dynamic_hooks) {
                scanPrintf("  - %s\n", fName.c_str());
            }
        }
        if (!standalone_hooks.empty()) {
            scanPrintf("HOOK (standalone script unsupported):\n");
            for (const auto& file : standalone_hooks) {
                scanPrintf("  - %s\n", file.c_str());
            }
        }
        for (const auto& message : scan_errors) {
            scanPrintf("SCAN ERROR %s\n", message.c_str());
        }
        for (const auto& [setting, why] : setting_gaps) {
            scanPrintf("SETTING %s (%s)\n", setting.c_str(), why.c_str());
        }
        for (const auto& [opcode, offsets] : offset_requests) {
            scanPrintf("OFFSET %s (0x%x - 0x%x - %i):\n",
                get_opcode_name(opcode).c_str(),
                opcode, opcode & 0x3FF, opcode & 0x3FF);
            for (const auto& [offset, files] : offsets) {
                scanPrintf("  %s:\n", offset.c_str());
                for (auto fName : files) {
                    scanPrintf("    - %s\n", fName.c_str());
                }
            }
        }

        scanPrintf("\nSame but per-file:\n");
        // TODO: Sort
        std::map<std::string, std::set<std::string>> files;
        for (auto iter : unknown_opcodes) {
            auto& opcode = iter.first;
            for (auto fName : iter.second) {
                std::string oss = "OPCODE " + get_opcode_name(opcode) + " "
                    + toHexString(opcode & 0x3FF)
                    + " (" + toHexString(opcode) + ")";

                files[fName].insert(oss);
            }
        }
        for (const auto& [opcode, offsets] : offset_requests) {
            for (const auto& [offset, offsetFiles] : offsets) {
                for (auto fName : offsetFiles) {
                    std::string oss = "OFFSET " + get_opcode_name(opcode) + " " + offset
                        + " " + toHexString(opcode & 0x3FF)
                        + " (" + toHexString(opcode) + ")";

                    files[fName].insert(oss);
                }
            }
        }
        for (auto iter : sus_strings) {
            for (auto fName : iter.second) {
                files[fName].insert(std::string("METARULE ") + iter.first);
            }
        }
        for (const auto& [hookId, hookFiles] : unknown_hooks) {
            for (auto fName : hookFiles) {
                std::string oss = "HOOK " + get_hook_name(hookId) + " "
                    + " (" + std::to_string(hookId) + ")";

                files[fName].insert(oss);
            }
        }
        for (const auto& [opcode, stubFiles] : stub_opcodes) {
            for (auto fName : stubFiles) {
                files[fName].insert("STUB OPCODE " + get_opcode_name(opcode) + " " + toHexString(opcode & 0x3FF) + " (" + toHexString(opcode) + ")");
            }
        }
        for (const auto& [name, stubFiles] : stub_metarules) {
            for (auto fName : stubFiles) {
                files[fName].insert("STUB METARULE " + name);
            }
        }
        for (const auto& file : standalone_hooks) {
            files[file].insert("HOOK (standalone script unsupported)");
        }
        for (auto iter : files) {
            scanPrintf("%s:\n", iter.first.c_str());
            for (auto s : iter.second) {
                scanPrintf("  - %s\n", s.c_str());
            }
        }
    }
    scanPrintf("Done\n");

    scanPrintf("\n\n");

    int gaps = static_cast<int>(unknown_opcodes.size() + sus_strings.size() + unknown_hooks.size() + stub_opcodes.size() + stub_metarules.size() + setting_gaps.size() + (dynamic_hooks.empty() ? 0 : 1) + (standalone_hooks.empty() ? 0 : 1));
    for (const auto& [opcode, offsets] : offset_requests) {
        gaps += static_cast<int>(offsets.size());
    }
    return gaps;
}

// The mounted .dat or folder [filePath] is read from: the first data path
// that has it, as the game's own file lookup (xfileOpen) goes.
std::string scan_source_of(const std::string& filePath)
{
    for (const fallout::XBase* xbase = fallout::xbaseGetFirst(); xbase != nullptr; xbase = xbase->next) {
        if (xbase->isDbase) {
            fallout::DFile* dfile = fallout::dfileOpen(xbase->dbase, filePath.c_str(), "rb");
            if (dfile != nullptr) {
                fallout::dfileClose(dfile);
                return xbase->path;
            }
        } else {
            std::string path = std::string(xbase->path) + "\\" + filePath;
            fallout::compat_windows_path_to_native(&path[0]);
            struct stat fileStat;
            if (stat(path.c_str(), &fileStat) == 0) {
                return xbase->path;
            }
        }
    }
    return "?";
}

// note_sound_file for each file in the game's [folder] (a game path, like
// "data\sound") and below.
void note_sound_folder(const std::string& folder)
{
    char path[COMPAT_MAX_PATH];
    snprintf(path, sizeof(path), "%s", folder.c_str());
#ifndef _WIN32
    for (char* ch = path; *ch != '\0'; ch++) {
        if (*ch == '\\') {
            *ch = '/';
        }
    }
#endif
    fallout::compat_resolve_path(path);

    size_t length = strlen(path);
    while (length > 1 && (path[length - 1] == '/' || path[length - 1] == '\\')) {
        path[--length] = '\0';
    }

    struct stat folderStat;
    if (length == 0 || stat(path, &folderStat) != 0 || (folderStat.st_mode & S_IFDIR) == 0) {
        return;
    }

    for (auto dirEntry : directory_iterator(path)) {
        std::string entryPath = dirEntry.path();
        if (dirEntry.is_directory()) {
            note_sound_folder(entryPath);
        } else if (dirEntry.is_regular_file()) {
            note_sound_file(entryPath);
        }
    }
}

// Scans what the game mounted: its scripts, the loose sound files and the
// settings of ddraw.ini.
void scan_mounted()
{
    scan_load_scripting_settings(fallout::gSfallConfig);
    auto fileList = [](const std::string& mask) {
        std::vector<std::string> names;
        char** files = nullptr;
        int count = fallout::fileNameListInit(mask.c_str(), &files);
        for (int index = 0; index < count; index++) {
            names.emplace_back(files[index]);
        }
        if (count > 0) {
            fallout::fileNameListFree(&files, 0);
        }
        return names;
    };

    std::set<std::string> paths;
    for (const auto& file : fileList("scripts\\*.int")) {
        paths.insert(to_lower("scripts\\" + file));
    }

    char* masks = nullptr;
    fallout::configGetString(&fallout::gSfallConfig, "Scripts", "GlobalScriptPaths", &masks);
    for (const auto& path : fallout::sfallGlobalScriptList(masks != nullptr ? masks : "", fileList,
             [](const std::string& name) { return fallout::sfall_gl_scr_is_game_script((name + ".int").c_str()); })) {
        paths.insert(path);
    }

    for (const auto& path : paths) {
        check_file(path, scan_source_of(path) + " -> " + path);
    }

    // The loose sound files sfall's AllowDShowSound looks at: the music
    // folders and sound\ in the patches folder.
    std::string patchesSound = fallout::settings.system.master_patches_path + "\\sound";
    std::string musicPaths[] = { patchesSound, fallout::settings.sound.music_path1, fallout::settings.sound.music_path2 };
    for (const auto& folder : musicPaths) {
        note_sound_folder(folder);
    }

    scan_settings(fallout::gSfallConfig, SFALL_CONFIG_FILE_NAME);
}

void checkScriptsOpcodes()
{
    if (fallout::settings.debug.scan_unimplemented) {
        gScanUnimplementedEnabled = true;
    }
    if (!gScanUnimplementedEnabled || gScanUnimplementedFolderMode) {
        return;
    }

    scanUnimplementedReset();
    scanReportOpen();

    scan_mounted();

    int gaps = scanUnimplementedReport();
    scanReportClose();
    if (gScanUnimplementedExit) {
        exit(scanUnimplementedExitCode(gaps));
    }
}
