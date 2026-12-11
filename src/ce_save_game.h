#ifndef CE_SAVE_GAME_H
#define CE_SAVE_GAME_H

namespace fallout {

bool ceSaveGameData(const char* path, bool automaticSuspend = false);
bool ceUsesLegacySfallObjectId(const char* path);
void ceLoadGameData(const char* path);
void ceLoadMapTileEncoding(const char* slotDir);

} // namespace fallout

#endif /* CE_SAVE_GAME_H */
