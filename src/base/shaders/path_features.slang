// What a shader of paths is told when its pipeline is made, one bit each: FastFeature in base/fast_paths.h, where the words are. The bits
// that are missing here concern the C++ side.
public static const uint kCompactHits = 1 << 1, kTextureCones = 1 << 2, kEarlyRoulette = 1 << 3, kOneLaterRay = 1 << 5, kOneVisibleRay = 1 << 6;
public static const uint kLampsInShader = 1 << 8, kMovingHits = 1 << 10, kDeformingHits = 1 << 11, kMirrorsMove = 1 << 12, kWetInShader = 1 << 13;
public static const uint kPanesInShader = 1 << 14, kMovingShadows = 1 << 15, kOneLamp = 1 << 16, kClearInShader = 1 << 17, kPoolAlone = 1 << 18;
public static const uint kLeavesInShader = 1 << 19, kBareInShader = 1 << 20, kAgedInShader = 1 << 21, kFreeInShader = 1 << 22;
