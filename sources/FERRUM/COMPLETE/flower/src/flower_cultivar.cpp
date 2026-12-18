#include "flower_cultivar.h"

#include "flower_builder.h"

#include <cmath>

namespace flower {

FlowerState synthesizeCultivar(FlowerBuilder &builder, const CultivarSettings &settings) {
    builder.setAging(0.0f);
    builder.setAnomalyRate(settings.anomalyRate);
    return builder.build(settings.seed, settings.layout, settings.pigment);
}

QJsonObject cultivarJson(const FlowerState &state) {
    const auto &recipe = state.recipe;
    return {
        {"seed", state.seed},
        {"genus", genusName(recipe.genus)},
        {"genus_index", static_cast<int>(recipe.genus)},
        {"alpha", recipe.alpha}, {"mu", recipe.mu}, {"eps", recipe.eps},
        {"petals", recipe.petals}, {"layers", recipe.layers},
        {"twist", recipe.twist}, {"flare", recipe.flare}, {"strain", recipe.strain},
        {"aging", recipe.aging}, {"turgor", recipe.turgor},
        {"anomalyRate", recipe.anomalyRate},
        {"c1_hex", recipe.c1.name()}, {"c2_hex", recipe.c2.name()},
        {"layout", recipe.layout == BloomLayout::Cluster ? "cluster" : "single"},
        {"pigment", recipe.pigment == PigmentStyle::Spatial ? "spatial" : "uniform"},
        {"identity", "ALCHYMISTA"}, {"version", 2},
    };
}

std::optional<CultivarSettings> readCultivar(const QJsonObject &json) {
    const QJsonValue version = json.value("version");
    const bool legacy = version == QJsonValue(1);
    const QString seed = json.value("seed").toString();
    const double aging = json.value("aging").toDouble(-1.0);
    const double rate = json.value("anomalyRate").toDouble(-1.0);
    if ((!legacy && version != QJsonValue(2)) || json.value("identity") != QJsonValue("ALCHYMISTA")
        || seed.trimmed().isEmpty() || aging < 0.0 || aging > 1.0 || rate < 0.0 || rate > 0.150001) {
        return std::nullopt;
    }

    CultivarSettings settings;
    settings.seed = seed;
    settings.agingPercent = static_cast<int>(std::lround(aging * 100.0));
    settings.anomalyRate = static_cast<float>(rate);
    if (legacy) {
        settings.pigment = PigmentStyle::Uniform;
        return settings;
    }

    const QString layout = json.value("layout").toString();
    const QString pigment = json.value("pigment").toString();
    if ((layout != "single" && layout != "cluster") || (pigment != "uniform" && pigment != "spatial"))
        return std::nullopt;

    settings.layout = layout == "cluster" ? BloomLayout::Cluster : BloomLayout::Single;
    settings.pigment = pigment == "spatial" ? PigmentStyle::Spatial : PigmentStyle::Uniform;
    return settings;
}

}  // namespace flower
