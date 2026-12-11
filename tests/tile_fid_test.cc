// sfall's MoreTiles (Tiles.cpp, always on): tile FIDs and the map squares'
// floor and roof halves carry a 14-bit tile number (16384 tiles) and 2 bits
// of flags, where the original game had 12 and 4. Other art keeps 12 bits.

#include <stdio.h>
#include <stdlib.h>

#include "art.h"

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
    // A square: floor 0x2ABC, roof 0x3123 marked always hidden.
    int square = 0x2ABC | ((0x3123 | (static_cast<int>(TileFlags::AlwaysHidden) << 14)) << 16);
    CHECK(FloorTileFrmId(square).frameId() == 0x2ABC);
    CHECK(FloorTileFrmId(square).flags() == TileFlags::None);
    CHECK(RoofTileFrmId(square).frameId() == 0x3123);
    CHECK(RoofTileFrmId(square).flags() == TileFlags::AlwaysHidden);

    // Built back the same.
    TileFrmId rebuilt(FloorTileFrmId(static_cast<TileFrameId>(0x2ABC), TileFlags::None),
        RoofTileFrmId(static_cast<TileFrameId>(0x3123), TileFlags::AlwaysHidden));
    CHECK(rebuilt.fid() == square);

    // Temporarily hidden is the low flag bit, above the tile number.
    CHECK(FloorTileFrmId(static_cast<TileFrameId>(16383), TileFlags::TemporarilyHidden).fid() == (0x3FFF | 0x4000));

    // A tile's art FID: the number in the low 14 bits.
    FrmId tile = FrmId(static_cast<TileFrameId>(12345));
    CHECK(tile.fid() == ((OBJ_TYPE_TILE << 24) | 12345));
    CHECK(FrmId(tile.fid()).frameId() == 12345);
    CHECK(FrmId(tile.fid()).valid());
    CHECK(static_cast<int>(TileFrameId::Last) == 16383);

    // Other art keeps 12 bits, the next 4 are the weapon code.
    int itemFid = (OBJ_TYPE_ITEM << 24) | (3 << 12) | 0x123;
    CHECK(FrmId(itemFid).frameId() == 0x123);
    CHECK(FrmId::frameIdFromFidPublic(itemFid) == 0x123);
    CHECK(FrmId::weaponAnimationFromFidPublic(itemFid) == static_cast<WeaponAnimation>(3));

    constexpr auto legacyEncoding = MapTileEncoding::Legacy12;
    constexpr auto moreTilesEncoding = MapTileEncoding::MoreTiles14;
    // No flags: the same either way.
    CHECK(decodeMapTileSquare(0x0123 | (0x0456 << 16), legacyEncoding) == (0x0123 | (0x0456 << 16)));
    // Roof 0x456 temporarily hidden (bit 12), floor 0x123 always hidden (bit 13).
    int legacy = (0x0123 | 0x2000) | ((0x0456 | 0x1000) << 16);
    int converted = decodeMapTileSquare(legacy, legacyEncoding);
    CHECK(FloorTileFrmId(converted).frameId() == 0x123);
    CHECK(FloorTileFrmId(converted).flags() == TileFlags::AlwaysHidden);
    CHECK(RoofTileFrmId(converted).frameId() == 0x456);
    CHECK(RoofTileFrmId(converted).flags() == TileFlags::TemporarilyHidden);
    CHECK(FloorTileFrmId(decodeMapTileSquare(0x2001, legacyEncoding)).frameId() == 1);
    // The old "no tile" (4095, all flags) is the new one.
    CHECK(RoofTileFrmId(decodeMapTileSquare(0xFFFF << 16, legacyEncoding)).frameId() == static_cast<int>(TileFrameId::Last));
    CHECK(FloorTileFrmId(decodeMapTileSquare(0x0FFF | 0x1000, legacyEncoding)).frameId() == static_cast<int>(TileFrameId::Last));
    CHECK(encodeMapTileSquare(converted, legacyEncoding) == legacy);
    CHECK(!mapTileSquareNeedsMoreTiles(converted));
    CHECK(!mapTileSquareNeedsMoreTiles(decodeMapTileSquare(0xFFFF, legacyEncoding)));
    CHECK(mapTileSquareNeedsMoreTiles(0x1000));
    CHECK(mapTileSquareNeedsMoreTiles(0x1000 << 16));
    CHECK(encodeMapTileSquare(0x2001, moreTilesEncoding) == 0x2001);
    // A 14-bit square in a list that long is left alone.
    CHECK(decodeMapTileSquare(0x2ABC | (0x3123 << 16), moreTilesEncoding) == (0x2ABC | (0x3123 << 16)));
    // Format is selected before any tile is read. A tagged map wins over a
    // legacy slot, and the exact same bytes can occur in either format.
    CHECK(mapTileEncoding(kMoreTilesMapSignature, 12, legacyEncoding) == moreTilesEncoding);
    CHECK(mapTileEncoding(kLegacyTilesMapSignature, 14, moreTilesEncoding) == legacyEncoding);
    CHECK(mapTileEncoding(0, 14, legacyEncoding) == moreTilesEncoding);
    CHECK(mapTileEncoding(0, 12, moreTilesEncoding) == legacyEncoding);
    CHECK(mapTileEncoding(0, 0, legacyEncoding) == legacyEncoding);
    CHECK(mapTileEncoding(0, 0, moreTilesEncoding) == moreTilesEncoding);
    // The same bytes are tile 8193 when written by MoreTiles.
    CHECK(FloorTileFrmId(decodeMapTileSquare(0x2001, moreTilesEncoding)).frameId() == 8193);

    printf("tile_fid_test: ok\n");
    return EXIT_SUCCESS;
}
