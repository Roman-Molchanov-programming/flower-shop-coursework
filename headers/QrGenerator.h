#ifndef QRGENERATOR_H
#define QRGENERATOR_H

#include <QImage>
#include <string>
#include <vector>

class QrGenerator {
public:
    static bool encodeText(const std::string& text, std::vector<std::vector<bool>>& matrix);
    static QImage renderToImage(const std::string& text, int moduleSize = 10, int quietZoneModules = 4);
};

#endif
