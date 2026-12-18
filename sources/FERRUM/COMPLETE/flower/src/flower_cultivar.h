#pragma once

#include "flower_types.h"

#include <QJsonObject>
#include <optional>

namespace flower {

class FlowerBuilder;

struct CultivarSettings {
    QString seed;
    int agingPercent = 0;
    float anomalyRate = 0.0f;
    BloomLayout layout = BloomLayout::Single;
    PigmentStyle pigment = PigmentStyle::Spatial;
};

FlowerState synthesizeCultivar(FlowerBuilder &builder, const CultivarSettings &settings);
QJsonObject cultivarJson(const FlowerState &state);
std::optional<CultivarSettings> readCultivar(const QJsonObject &json);

}  // namespace flower
