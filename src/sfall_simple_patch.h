#ifndef FALLOUT_SFALL_SIMPLE_PATCH_H_
#define FALLOUT_SFALL_SIMPLE_PATCH_H_

namespace fallout {

// The value sfall's SimplePatch<DWORD> puts in the game for a ddraw.ini
// number: [configured] when it's [defaultValue], otherwise held in
// [minValue, maxValue]. The setting is unsigned, so a negative number is
// above [maxValue].
inline int sfallSimplePatchValue(int configured, int defaultValue, int minValue, int maxValue)
{
    if (configured == defaultValue) {
        return configured;
    }

    unsigned int value = static_cast<unsigned int>(configured);
    if (value < static_cast<unsigned int>(minValue)) {
        return minValue;
    }
    if (value > static_cast<unsigned int>(maxValue)) {
        return maxValue;
    }
    return configured;
}

} // namespace fallout

#endif /* FALLOUT_SFALL_SIMPLE_PATCH_H_ */
