// Registered sfall opcodes and metarules that do nothing yet (sfall_stubs.h).

#include <stdio.h>
#include <stdlib.h>

#include "sfall_stubs.h"

#define CHECK(condition)                                                  \
    do {                                                                  \
        if (!(condition)) {                                               \
            fprintf(stderr, "FAIL: line %d: %s\n", __LINE__, #condition); \
            exit(EXIT_FAILURE);                                           \
        }                                                                 \
    } while (false)

using namespace fallout;

int main()
{
    CHECK(!sfallOpcodeIsStub(0x8215));
    sfallMarkOpcodeStub(0x8215);
    CHECK(sfallOpcodeIsStub(0x8215));
    CHECK(!sfallOpcodeIsStub(0x8216));

    CHECK(!sfallMetaruleIsStub("set_dude_obj"));
    sfallMarkMetaruleStub("set_dude_obj");
    CHECK(sfallMetaruleIsStub("set_dude_obj"));
    CHECK(sfallMetaruleIsStub("SET_DUDE_OBJ"));
    CHECK(!sfallMetaruleIsStub("set_dude"));

    printf("sfall_stubs_test: ok\n");
    return EXIT_SUCCESS;
}
