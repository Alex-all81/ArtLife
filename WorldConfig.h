#pragma once
#include <string>
#include <fstream>
#include <nlohmann/json.hpp>

const std::string SIM_VERSION = "mvp/0";

struct WorldConfig {
    int grid_width = 256;
    int grid_height = 256;
    int initial_animals = 1000;
    int initial_plants = 5000;
    float sunlight_base = 1.5f;
    float min_sunlight = 0.5f;
    float max_sunlight = 2.5f;
    bool seasons_enabled = false;
    int seasons_period = 1000;
    float fertility_decay = 0.001f;
    float mutation_step = 0.1f;
    float replace_factor = 0.1f;
    float initial_herbivore_ratio = 0.5f;
    int base_max_age = 250;
    
    // --- Настраиваемые биологические константы мира ---
    float maturation_mult = 12.0f;          // Коэффициент времени созревания
    float maturation_add = 10.0f;           // Базовое слагаемое созревания
    float lifespan_mult = 5.0f;             // Коэффициент квадратичной компенсации возраста
    float coop_mult = 0.3f;                 // Коэффициент кооперации в бою
    float altruism_threshold = 0.1f;        // Порог альтруизма для дележа
    float altruism_parent_threshold = 0.6f; // Порог энергии родителя для дележа
    float altruism_parent_reserve = 0.5f;   // Резерв энергии родителя
    float altruism_transfer_mult = 0.3f;    // Доля передаваемой энергии
    float altruism_target_threshold = 0.5f; // Максимальная сытость цели для помощи
    float child_eff_boost = 0.5f;           // Базовая эффективность детской диеты
    float drag_mult = 2.5f;                 // Множитель сопротивления движению
    
    int record_interval = 500;
    std::string records_dir = "records";
    std::string saves_dir = "saves";

    void loadFromJson(const nlohmann::json& j) {
        grid_width = j.value("grid_width", grid_width);
        grid_height = j.value("grid_height", grid_height);
        initial_animals = j.value("initial_animals", initial_animals);
        initial_plants = j.value("initial_plants", initial_plants);
        sunlight_base = j.value("sunlight_base", sunlight_base);
        min_sunlight = j.value("min_sunlight", min_sunlight);
        max_sunlight = j.value("max_sunlight", max_sunlight);
        seasons_enabled = j.value("seasons_enabled", seasons_enabled);
        seasons_period = j.value("seasons_period", seasons_period);
        fertility_decay = j.value("fertility_decay", fertility_decay);
        mutation_step = j.value("mutation_step", mutation_step);
        replace_factor = j.value("replace_factor", replace_factor);
        initial_herbivore_ratio = j.value("initial_herbivore_ratio", initial_herbivore_ratio);
        base_max_age = j.value("base_max_age", base_max_age);
        
        maturation_mult = j.value("maturation_mult", maturation_mult);
        maturation_add = j.value("maturation_add", maturation_add);
        lifespan_mult = j.value("lifespan_mult", lifespan_mult);
        coop_mult = j.value("coop_mult", coop_mult);
        altruism_threshold = j.value("altruism_threshold", altruism_threshold);
        altruism_parent_threshold = j.value("altruism_parent_threshold", altruism_parent_threshold);
        altruism_parent_reserve = j.value("altruism_parent_reserve", altruism_parent_reserve);
        altruism_transfer_mult = j.value("altruism_transfer_mult", altruism_transfer_mult);
        altruism_target_threshold = j.value("altruism_target_threshold", altruism_target_threshold);
        child_eff_boost = j.value("child_eff_boost", child_eff_boost);
        drag_mult = j.value("drag_mult", drag_mult);
        
        record_interval = j.value("record_interval", record_interval);
        records_dir = j.value("records_dir", records_dir);
        saves_dir = j.value("saves_dir", saves_dir);
    }

    bool loadFromFile(const std::string& filepath) {
        std::ifstream f(filepath);
        if (!f.is_open()) return false;
        try {
            nlohmann::json j = nlohmann::json::parse(f);
            loadFromJson(j);
            return true;
        } catch (...) {
            return false;
        }
    }

    void saveToFile(const std::string& filepath) const {
        std::ofstream f(filepath);
        if (!f.is_open()) return;
        nlohmann::json j;
        j["grid_width"] = grid_width;
        j["grid_height"] = grid_height;
        j["initial_animals"] = initial_animals;
        j["initial_plants"] = initial_plants;
        j["sunlight_base"] = sunlight_base;
        j["min_sunlight"] = min_sunlight;
        j["max_sunlight"] = max_sunlight;
        j["seasons_enabled"] = seasons_enabled;
        j["seasons_period"] = seasons_period;
        j["fertility_decay"] = fertility_decay;
        j["mutation_step"] = mutation_step;
        j["replace_factor"] = replace_factor;
        j["initial_herbivore_ratio"] = initial_herbivore_ratio;
        j["base_max_age"] = base_max_age;
        
        j["maturation_mult"] = maturation_mult;
        j["maturation_add"] = maturation_add;
        j["lifespan_mult"] = lifespan_mult;
        j["coop_mult"] = coop_mult;
        j["altruism_threshold"] = altruism_threshold;
        j["altruism_parent_threshold"] = altruism_parent_threshold;
        j["altruism_parent_reserve"] = altruism_parent_reserve;
        j["altruism_transfer_mult"] = altruism_transfer_mult;
        j["altruism_target_threshold"] = altruism_target_threshold;
        j["child_eff_boost"] = child_eff_boost;
        j["drag_mult"] = drag_mult;
        
        j["record_interval"] = record_interval;
        j["records_dir"] = records_dir;
        j["saves_dir"] = saves_dir;
        f << j.dump(4);
    }
};
