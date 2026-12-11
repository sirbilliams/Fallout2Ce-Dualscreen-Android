#include "sfall_stubs.h"

#include <ctype.h>

#include <set>
#include <string>

namespace fallout {

namespace {

    std::set<int>& opcodeStubs()
    {
        static std::set<int> stubs;
        return stubs;
    }

    std::set<std::string>& metaruleStubs()
    {
        static std::set<std::string> stubs;
        return stubs;
    }

    std::string lowercase(const char* name)
    {
        std::string result = name != nullptr ? name : "";
        for (char& ch : result) {
            ch = static_cast<char>(tolower(static_cast<unsigned char>(ch)));
        }
        return result;
    }

} // namespace

void sfallMarkOpcodeStub(int opcode)
{
    opcodeStubs().insert(opcode);
}

bool sfallOpcodeIsStub(int opcode)
{
    return opcodeStubs().count(opcode) != 0;
}

void sfallMarkMetaruleStub(const char* name)
{
    metaruleStubs().insert(lowercase(name));
}

bool sfallMetaruleIsStub(const char* name)
{
    return metaruleStubs().count(lowercase(name)) != 0;
}

} // namespace fallout
