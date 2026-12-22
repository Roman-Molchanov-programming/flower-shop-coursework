#include "QrGenerator.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace {

constexpr std::array<int, 256> buildGfExp() {
    std::array<int, 256> exp{};
    int x = 1;
    for (int i = 0; i < 255; ++i) {
        exp[i] = x;
        x <<= 1;
        if (x & 0x100) {
            x ^= 0x11D;
        }
    }
    exp[255] = exp[0];
    return exp;
}

constexpr std::array<int, 256> buildGfLog(const std::array<int, 256>& exp) {
    std::array<int, 256> log{};
    for (int i = 0; i < 255; ++i) {
        log[exp[i]] = i;
    }
    return log;
}

constexpr auto GF_EXP = buildGfExp();
constexpr auto GF_LOG = buildGfLog(GF_EXP);

int gfMul(int a, int b) {
    if (a == 0 || b == 0) return 0;
    return GF_EXP[(GF_LOG[a] + GF_LOG[b]) % 255];
}

std::vector<int> rsGeneratorPoly(int ecLen) {
    std::vector<int> poly{1};
    for (int i = 0; i < ecLen; ++i) {
        std::vector<int> next(poly.size() + 1, 0);
        const int factor = GF_EXP[i];
        for (size_t j = 0; j < poly.size(); ++j) {
            next[j] ^= poly[j];
            next[j + 1] ^= gfMul(poly[j], factor);
        }
        poly = std::move(next);
    }
    return poly;
}

std::vector<int> rsComputeEc(const std::vector<int>& data, int ecLen) {
    const auto gen = rsGeneratorPoly(ecLen);
    std::vector<int> rem(ecLen, 0);
    for (int d : data) {
        const int factor = d ^ rem[0];
        for (int i = 0; i < ecLen - 1; ++i) {
            rem[i] = rem[i + 1];
        }
        rem[ecLen - 1] = 0;
        for (int i = 0; i < ecLen; ++i) {
            rem[i] ^= gfMul(gen[i + 1], factor);
        }
    }
    return rem;
}

struct VersionSpecM {
    int version;
    int totalCodewords;
    int ecCodewordsPerBlock;
    int numBlocksG1;
    int dataCodewordsG1;
    int numBlocksG2;
    int dataCodewordsG2;
};

constexpr std::array<VersionSpecM, 10> VERSION_SPECS_M = {{
    {1,  26,  10, 1, 16, 0, 0},
    {2,  44,  16, 1, 28, 0, 0},
    {3,  70,  26, 1, 44, 0, 0},
    {4,  100, 18, 2, 32, 0, 0},
    {5,  134, 24, 2, 43, 0, 0},
    {6,  172, 16, 4, 27, 0, 0},
    {7,  196, 18, 4, 31, 0, 0},
    {8,  242, 22, 2, 38, 2, 39},
    {9,  292, 22, 3, 36, 2, 37},
    {10, 346, 26, 4, 43, 1, 44},
}};

int totalDataCapacityBytes(const VersionSpecM& spec) {
    const int totalDataCodewords = spec.numBlocksG1 * spec.dataCodewordsG1 + spec.numBlocksG2 * spec.dataCodewordsG2;
    const int countBits = (spec.version <= 9) ? 8 : 16;
    const int overheadBits = 4 + countBits;
    const int availableBits = totalDataCodewords * 8 - overheadBits;
    return std::max(0, availableBits / 8);
}

struct BitStream {
    std::vector<int> bits;
    void appendBits(int val, int numBits) {
        for (int i = numBits - 1; i >= 0; --i) {
            bits.push_back((val >> i) & 1);
        }
    }
};

void placeFinderPattern(std::vector<std::vector<int>>& grid, std::vector<std::vector<bool>>& isFunc, int topR, int leftC, int size) {
    for (int dr = -1; dr <= 7; ++dr) {
        for (int dc = -1; dc <= 7; ++dc) {
            const int r = topR + dr;
            const int c = leftC + dc;
            if (r < 0 || r >= size || c < 0 || c >= size) continue;
            bool dark = false;
            if (dr >= 0 && dr <= 6 && dc >= 0 && dc <= 6) {
                if (dr == 0 || dr == 6 || dc == 0 || dc == 6) {
                    dark = true;
                } else if (dr >= 2 && dr <= 4 && dc >= 2 && dc <= 4) {
                    dark = true;
                }
            }
            grid[r][c] = dark ? 1 : 0;
            isFunc[r][c] = true;
        }
    }
}

void placeAlignmentPattern(std::vector<std::vector<int>>& grid, std::vector<std::vector<bool>>& isFunc, int centerR, int centerC) {
    for (int dr = -2; dr <= 2; ++dr) {
        for (int dc = -2; dc <= 2; ++dc) {
            const int r = centerR + dr;
            const int c = centerC + dc;
            const int dist = std::max(std::abs(dr), std::abs(dc));
            const bool dark = (dist == 2 || dist == 0);
            grid[r][c] = dark ? 1 : 0;
            isFunc[r][c] = true;
        }
    }
}

void placeAllAlignmentPatterns(std::vector<std::vector<int>>& grid,
                               std::vector<std::vector<bool>>& isFunc,
                               int version,
                               int size) {
    static constexpr std::array<std::array<int, 3>, 10> kAlignCenters = {{
        {0, 0, 0},       // v1 (none)
        {6, 18, 0},      // v2
        {6, 22, 0},      // v3
        {6, 26, 0},      // v4
        {6, 30, 0},      // v5
        {6, 34, 0},      // v6
        {6, 22, 38},     // v7
        {6, 24, 42},     // v8
        {6, 26, 46},     // v9
        {6, 28, 50},     // v10
    }};
    if (version < 2 || version > 10) {
        return;
    }
    const auto& coords = kAlignCenters[static_cast<size_t>(version - 1)];
    for (int r : coords) {
        if (r == 0) continue;
        for (int c : coords) {
            if (c == 0) continue;
            const bool overlapsTopLeft = (r <= 8 && c <= 8);
            const bool overlapsTopRight = (r <= 8 && c >= size - 9);
            const bool overlapsBottomLeft = (r >= size - 9 && c <= 8);
            if (!overlapsTopLeft && !overlapsTopRight && !overlapsBottomLeft) {
                placeAlignmentPattern(grid, isFunc, r, c);
            }
        }
    }
}

bool maskCondition(int maskId, int r, int c) {
    switch (maskId) {
    case 0: return ((r + c) % 2) == 0;
    case 1: return (r % 2) == 0;
    case 2: return (c % 3) == 0;
    case 3: return ((r + c) % 3) == 0;
    case 4: return (((r / 2) + (c / 3)) % 2) == 0;
    case 5: return (((r * c) % 2) + ((r * c) % 3)) == 0;
    case 6: return ((((r * c) % 2) + ((r * c) % 3)) % 2) == 0;
    case 7: return ((((r + c) % 2) + ((r * c) % 3)) % 2) == 0;
    default: return false;
    }
}

void writeFormatBits(std::vector<std::vector<int>>& grid, int size, int maskId) {
    const int data = (0 << 3) | (maskId & 0x7);
    int rem = data << 10;
    constexpr int poly = 0x537;
    for (int i = 14; i >= 10; --i) {
        if ((rem >> i) & 1) {
            rem ^= (poly << (i - 10));
        }
    }
    const int formatBits = ((data << 10) | rem) ^ 0x5412;

    for (int i = 0; i < 15; ++i) {
        const int bit = (formatBits >> (14 - i)) & 1;
        // Copy 1: top-left finder (horizontal left-to-right, then vertical bottom-to-top)
        if (i < 6) {
            grid[8][i] = bit;
        } else if (i == 6) {
            grid[8][7] = bit;
        } else if (i == 7) {
            grid[8][8] = bit;
        } else if (i == 8) {
            grid[7][8] = bit;
        } else {
            grid[14 - i][8] = bit;
        }

        // Copy 2: bottom-left vertical (7 bits below dark module) + top-right horizontal (8 bits)
        if (i < 7) {
            grid[size - 1 - i][8] = bit;
        } else {
            grid[8][size - 15 + i] = bit;
        }
    }
}

void writeVersionBits(std::vector<std::vector<int>>& grid, int size, int version) {
    if (version < 7) return;
    int rem = version << 12;
    constexpr int poly = 0x1F25;
    for (int i = 17; i >= 12; --i) {
        if ((rem >> i) & 1) {
            rem ^= (poly << (i - 12));
        }
    }
    const int verBits = (version << 12) | rem;
    for (int i = 0; i < 18; ++i) {
        const int bit = (verBits >> i) & 1;
        const int r = i / 3;
        const int c = size - 11 + (i % 3);
        grid[r][c] = bit;
        grid[c][r] = bit;
    }
}

int evaluatePenalty(const std::vector<std::vector<int>>& grid) {
    const int n = static_cast<int>(grid.size());
    int penalty = 0;

    for (int r = 0; r < n; ++r) {
        int run = 1;
        for (int c = 1; c < n; ++c) {
            if (grid[r][c] == grid[r][c - 1]) {
                ++run;
            } else {
                if (run >= 5) penalty += 3 + (run - 5);
                run = 1;
            }
        }
        if (run >= 5) penalty += 3 + (run - 5);
    }
    for (int c = 0; c < n; ++c) {
        int run = 1;
        for (int r = 1; r < n; ++r) {
            if (grid[r][c] == grid[r - 1][c]) {
                ++run;
            } else {
                if (run >= 5) penalty += 3 + (run - 5);
                run = 1;
            }
        }
        if (run >= 5) penalty += 3 + (run - 5);
    }

    for (int r = 0; r < n - 1; ++r) {
        for (int c = 0; c < n - 1; ++c) {
            const int v = grid[r][c];
            if (v == grid[r][c + 1] && v == grid[r + 1][c] && v == grid[r + 1][c + 1]) {
                penalty += 3;
            }
        }
    }

    int darkCount = 0;
    for (int r = 0; r < n; ++r) {
        for (int c = 0; c < n; ++c) {
            if (grid[r][c] == 1) ++darkCount;
        }
    }
    const int total = n * n;
    const int percent = (darkCount * 100) / std::max(1, total);
    const int prev5 = (percent / 5) * 5;
    const int next5 = prev5 + 5;
    penalty += std::min(std::abs(prev5 - 50), std::abs(next5 - 50)) * 2;

    return penalty;
}

const VersionSpecM* selectVersionSpec(int byteLen) {
    for (const auto& spec : VERSION_SPECS_M) {
        if (byteLen <= totalDataCapacityBytes(spec)) {
            return &spec;
        }
    }
    return nullptr;
}

std::vector<int> buildDataCodewords(const std::string& text, const VersionSpecM& spec) {
    const int byteLen = static_cast<int>(text.size());
    BitStream stream;
    stream.appendBits(0b0100, 4);
    const int countBits = (spec.version <= 9) ? 8 : 16;
    stream.appendBits(byteLen, countBits);
    for (unsigned char ch : text) {
        stream.appendBits(static_cast<int>(ch), 8);
    }

    const int totalDataCodewords = spec.numBlocksG1 * spec.dataCodewordsG1 +
                                   spec.numBlocksG2 * spec.dataCodewordsG2;
    const int maxBits = totalDataCodewords * 8;
    const int termBits = std::min(4, maxBits - static_cast<int>(stream.bits.size()));
    if (termBits > 0) {
        stream.appendBits(0, termBits);
    }
    while (static_cast<int>(stream.bits.size()) % 8 != 0) {
        stream.bits.push_back(0);
    }

    std::vector<int> dataCodewords;
    dataCodewords.reserve(static_cast<size_t>(totalDataCodewords));
    for (size_t i = 0; i + 7 < stream.bits.size(); i += 8) {
        int cw = 0;
        for (int b = 0; b < 8; ++b) {
            cw = (cw << 1) | stream.bits[i + static_cast<size_t>(b)];
        }
        dataCodewords.push_back(cw);
    }

    constexpr int kPadBytes[2] = {0xEC, 0x11};
    int padIdx = 0;
    while (static_cast<int>(dataCodewords.size()) < totalDataCodewords) {
        dataCodewords.push_back(kPadBytes[padIdx % 2]);
        ++padIdx;
    }
    return dataCodewords;
}

std::vector<int> interleaveWithReedSolomon(const std::vector<int>& dataCodewords, const VersionSpecM& spec) {
    std::vector<std::vector<int>> dataBlocks;
    std::vector<std::vector<int>> ecBlocks;
    size_t offset = 0;

    const auto appendGroup = [&](int count, int blockSize) {
        for (int b = 0; b < count; ++b) {
            std::vector<int> blk(
                dataCodewords.begin() + static_cast<std::ptrdiff_t>(offset),
                dataCodewords.begin() + static_cast<std::ptrdiff_t>(offset + static_cast<size_t>(blockSize)));
            offset += static_cast<size_t>(blockSize);
            ecBlocks.push_back(rsComputeEc(blk, spec.ecCodewordsPerBlock));
            dataBlocks.push_back(std::move(blk));
        }
    };
    appendGroup(spec.numBlocksG1, spec.dataCodewordsG1);
    appendGroup(spec.numBlocksG2, spec.dataCodewordsG2);

    std::vector<int> finalStream;
    size_t maxDataLen = 0;
    for (const auto& blk : dataBlocks) {
        maxDataLen = std::max(maxDataLen, blk.size());
    }
    for (size_t i = 0; i < maxDataLen; ++i) {
        for (const auto& blk : dataBlocks) {
            if (i < blk.size()) {
                finalStream.push_back(blk[i]);
            }
        }
    }
    for (int i = 0; i < spec.ecCodewordsPerBlock; ++i) {
        for (const auto& blk : ecBlocks) {
            finalStream.push_back(blk[static_cast<size_t>(i)]);
        }
    }
    return finalStream;
}

void initFunctionPatterns(std::vector<std::vector<int>>& baseGrid,
                          std::vector<std::vector<bool>>& isFunc,
                          int version,
                          int size) {
    placeFinderPattern(baseGrid, isFunc, 0, 0, size);
    placeFinderPattern(baseGrid, isFunc, 0, size - 7, size);
    placeFinderPattern(baseGrid, isFunc, size - 7, 0, size);

    for (int i = 8; i < size - 8; ++i) {
        const int bit = (i % 2 == 0) ? 1 : 0;
        if (!isFunc[6][i]) {
            baseGrid[6][i] = bit;
            isFunc[6][i] = true;
        }
        if (!isFunc[i][6]) {
            baseGrid[i][6] = bit;
            isFunc[i][6] = true;
        }
    }

    placeAllAlignmentPatterns(baseGrid, isFunc, version, size);

    const int darkR = 4 * version + 9;
    baseGrid[darkR][8] = 1;
    isFunc[darkR][8] = true;

    for (int i = 0; i < 9 && i < size; ++i) {
        isFunc[i][8] = true;
        isFunc[8][i] = true;
    }
    for (int i = 0; i < 8; ++i) {
        isFunc[size - 1 - i][8] = true;
        isFunc[8][size - 1 - i] = true;
    }
    if (version >= 7) {
        for (int r = 0; r < 6; ++r) {
            for (int c = size - 11; c < size - 8; ++c) {
                isFunc[r][c] = true;
                isFunc[c][r] = true;
            }
        }
    }
}

void placeDataBits(std::vector<std::vector<int>>& baseGrid,
                   const std::vector<std::vector<bool>>& isFunc,
                   const std::vector<int>& finalStream,
                   int size) {
    int bitIndex = 0;
    const int totalBits = static_cast<int>(finalStream.size()) * 8;
    bool upward = true;

    for (int col = size - 1; col >= 1; col -= 2) {
        if (col == 6) {
            col = 5;
        }
        for (int step = 0; step < size; ++step) {
            const int r = upward ? (size - 1 - step) : step;
            for (int dx = 0; dx < 2; ++dx) {
                const int c = col - dx;
                if (isFunc[r][c]) {
                    continue;
                }
                int bit = 0;
                if (bitIndex < totalBits) {
                    const int cwIdx = bitIndex / 8;
                    const int bitOffset = 7 - (bitIndex % 8);
                    bit = (finalStream[static_cast<size_t>(cwIdx)] >> bitOffset) & 1;
                    ++bitIndex;
                }
                baseGrid[r][c] = bit;
            }
        }
        upward = !upward;
    }
}

std::vector<std::vector<int>> selectOptimalMask(const std::vector<std::vector<int>>& baseGrid,
                                                const std::vector<std::vector<bool>>& isFunc,
                                                int version,
                                                int size) {
    constexpr int kInitialBestPenalty = 1'000'000'000;
    int bestPenalty = kInitialBestPenalty;
    std::vector<std::vector<int>> bestGrid;

    for (int m = 0; m < 8; ++m) {
        auto candidate = baseGrid;
        for (int r = 0; r < size; ++r) {
            for (int c = 0; c < size; ++c) {
                if (!isFunc[r][c] && maskCondition(m, r, c)) {
                    candidate[r][c] ^= 1;
                }
            }
        }
        writeFormatBits(candidate, size, m);
        writeVersionBits(candidate, size, version);
        const int pen = evaluatePenalty(candidate);
        if (pen < bestPenalty) {
            bestPenalty = pen;
            bestGrid = std::move(candidate);
        }
    }
    return bestGrid;
}

} // namespace

bool QrGenerator::encodeText(const std::string& text, std::vector<std::vector<bool>>& matrix) {
    if (text.empty()) {
        return false;
    }
    const VersionSpecM* chosen = selectVersionSpec(static_cast<int>(text.size()));
    if (chosen == nullptr) {
        return false;
    }

    const auto dataCodewords = buildDataCodewords(text, *chosen);
    const auto finalStream = interleaveWithReedSolomon(dataCodewords, *chosen);

    const int size = chosen->version * 4 + 17;
    std::vector<std::vector<int>> baseGrid(static_cast<size_t>(size), std::vector<int>(static_cast<size_t>(size), 0));
    std::vector<std::vector<bool>> isFunc(static_cast<size_t>(size), std::vector<bool>(static_cast<size_t>(size), false));

    initFunctionPatterns(baseGrid, isFunc, chosen->version, size);
    placeDataBits(baseGrid, isFunc, finalStream, size);
    const auto bestGrid = selectOptimalMask(baseGrid, isFunc, chosen->version, size);

    matrix.assign(static_cast<size_t>(size), std::vector<bool>(static_cast<size_t>(size), false));
    for (int r = 0; r < size; ++r) {
        for (int c = 0; c < size; ++c) {
            matrix[static_cast<size_t>(r)][static_cast<size_t>(c)] =
                (bestGrid[static_cast<size_t>(r)][static_cast<size_t>(c)] == 1);
        }
    }
    return true;
}

QImage QrGenerator::renderToImage(const std::string& text, int moduleSize, int quietZoneModules) {
    std::vector<std::vector<bool>> matrix;
    if (!encodeText(text, matrix) || matrix.empty()) {
        return QImage();
    }
    const int modPx = std::max(4, moduleSize);
    const int qz = std::max(2, quietZoneModules);
    const int n = static_cast<int>(matrix.size());
    const int totalModules = n + qz * 2;
    const int imgPx = totalModules * modPx;

    QImage img(imgPx, imgPx, QImage::Format_RGB32);
    img.fill(Qt::white);

    for (int r = 0; r < n; ++r) {
        for (int c = 0; c < n; ++c) {
            if (matrix[static_cast<size_t>(r)][static_cast<size_t>(c)]) {
                const int x0 = (c + qz) * modPx;
                const int y0 = (r + qz) * modPx;
                for (int dy = 0; dy < modPx; ++dy) {
                    QRgb* line = reinterpret_cast<QRgb*>(img.scanLine(y0 + dy));
                    for (int dx = 0; dx < modPx; ++dx) {
                        line[x0 + dx] = qRgb(62, 38, 20);
                    }
                }
            }
        }
    }
    return img;
}
