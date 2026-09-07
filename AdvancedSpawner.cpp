#include "AdvancedSpawner.h"
#include "imgui.h"
#include "imgui_internal.h"
#include <fstream>
#include <nlohmann/json.hpp>
#include <random>
#include <numeric>
#include <cmath>
#include <cstdio>
#include <algorithm>

AdvancedSpawner::AdvancedSpawner() {
    // Инициализируем базовые гены животных дефолтными значениями
    animal_base_genes.size = 1.0f;
    animal_base_genes.speed = 0.5f;
    animal_base_genes.power = 1.0f;
    animal_base_genes.threshold = 0.7f;
    animal_base_genes.mutability = 0.1f;
    animal_base_genes.dietBias = 0.5f;
    animal_base_genes.impulsivity = 0.2f;
    animal_base_genes.sight = 0.5f;
    animal_base_genes.smell = 0.5f;
    animal_base_genes.socialBias = 0.0f;
    animal_base_genes.altruism = 0.0f;

    // Инициализируем базовые гены растений
    plant_base_genes.size = 1.0f;
    plant_base_genes.speed = 0.0f;
    plant_base_genes.power = 0.5f;
    plant_base_genes.threshold = 0.6f;
    plant_base_genes.mutability = 0.1f;
    plant_base_genes.dietBias = 0.0f;
    plant_base_genes.impulsivity = 0.0f;
    plant_base_genes.sight = 0.0f;
    plant_base_genes.smell = 0.0f;
    plant_base_genes.socialBias = 0.0f;
    plant_base_genes.altruism = 0.0f;

    loadPresets();
}

AdvancedSpawner::~AdvancedSpawner() {
}

SpawnerState AdvancedSpawner::getSpawnerState() const {
    SpawnerState s;
    s.animal_genes = animal_base_genes;
    s.animal_variance = animal_enable_variance;
    s.animal_spread = animal_variance_spread;
    s.animal_dist = animal_distribution_type;
    
    s.plant_genes = plant_base_genes;
    s.plant_variance = plant_enable_variance;
    s.plant_spread = plant_variance_spread;
    s.plant_dist = plant_distribution_type;
    s.plant_density = plant_density_per_cell;
    s.plant_variance_density = plant_density_variance;
    
    s.target_x = target_x;
    s.target_y = target_y;
    s.brush_mode = brush_mode;
    s.radius = radius;
    s.rect_w = rect_width;
    s.rect_h = rect_height;
    s.rotation = rotation;
    s.spawn_qty = spawn_quantity;
    s.dist_mode = distribution_mode;
    s.overwrite = overwrite_existing;
    return s;
}

void AdvancedSpawner::setSpawnerState(const SpawnerState& s) {
    animal_base_genes = s.animal_genes;
    animal_enable_variance = s.animal_variance;
    animal_variance_spread = s.animal_spread;
    animal_distribution_type = s.animal_dist;
    
    plant_base_genes = s.plant_genes;
    plant_enable_variance = s.plant_variance;
    plant_variance_spread = s.plant_spread;
    plant_distribution_type = s.plant_dist;
    plant_density_per_cell = s.plant_density;
    plant_density_variance = s.plant_variance_density;
    
    target_x = s.target_x;
    target_y = s.target_y;
    brush_mode = s.brush_mode;
    radius = s.radius;
    rect_width = s.rect_w;
    rect_height = s.rect_h;
    rotation = s.rotation;
    spawn_quantity = s.spawn_qty;
    distribution_mode = s.dist_mode;
    overwrite_existing = s.overwrite;
}

void AdvancedSpawner::loadPresets() {
    preset_names_animal.clear();
    preset_names_plant.clear();
    preset_names_animal.push_back("Custom (No Preset)");
    preset_names_plant.push_back("Custom (No Preset)");

    std::ifstream f("presets.json");
    if (!f.is_open()) return;

    try {
        nlohmann::json j;
        f >> j;
        for (auto& el : j.items()) {
            bool is_animal = el.value().value("is_animal", true);
            (is_animal ? preset_names_animal : preset_names_plant).push_back(el.key());
        }
    } catch (...) {}
}

void AdvancedSpawner::savePreset(const std::string& name, bool is_animal) {
    if (name.empty() || name == "Custom (No Preset)") return;

    nlohmann::json j;
    std::ifstream f_in("presets.json");
    if (f_in.is_open()) {
        try {
            f_in >> j;
        } catch (...) {}
        f_in.close();
    }

    nlohmann::json pj;
    pj["is_animal"] = is_animal;

    const Genes& g = is_animal ? animal_base_genes : plant_base_genes;
    pj["size"] = g.size;
    pj["speed"] = g.speed;
    pj["power"] = g.power;
    pj["threshold"] = g.threshold;
    pj["mutability"] = g.mutability;
    pj["dietBias"] = g.dietBias;
    pj["impulsivity"] = g.impulsivity;
    pj["sight"] = g.sight;
    pj["smell"] = g.smell;
    pj["socialBias"] = g.socialBias;
    pj["altruism"] = g.altruism;

    if (!is_animal) {
        pj["plant_density"] = plant_density_per_cell;
        pj["plant_density_var"] = plant_density_variance;
    }

    j[name] = pj;

    std::ofstream f_out("presets.json");
    if (f_out.is_open()) {
        f_out << j.dump(4);
    }

    loadPresets();

    // Выбираем созданный пресет в выпадающем списке того же типа
    std::vector<std::string>& names = is_animal ? preset_names_animal : preset_names_plant;
    int& idx = is_animal ? current_preset_idx_animal : current_preset_idx_plant;
    for (size_t i = 0; i < names.size(); ++i) {
        if (names[i] == name) {
            idx = static_cast<int>(i);
            break;
        }
    }
}

void AdvancedSpawner::applyPreset(const std::string& name) {
    if (name == "Custom (No Preset)") return;

    std::ifstream f("presets.json");
    if (!f.is_open()) return;

    try {
        nlohmann::json j;
        f >> j;
        if (j.contains(name)) {
            auto pj = j[name];
            bool is_animal = pj.value("is_animal", true);
            Genes& g = is_animal ? animal_base_genes : plant_base_genes;
            g.size = pj.value("size", g.size);
            g.speed = pj.value("speed", g.speed);
            g.power = pj.value("power", g.power);
            g.threshold = pj.value("threshold", g.threshold);
            g.mutability = pj.value("mutability", g.mutability);
            g.dietBias = pj.value("dietBias", g.dietBias);
            g.impulsivity = pj.value("impulsivity", g.impulsivity);
            g.sight = pj.value("sight", g.sight);
            g.smell = pj.value("smell", g.smell);
            g.socialBias = pj.value("socialBias", g.socialBias);
            g.altruism = pj.value("altruism", g.altruism);

            if (!is_animal) {
                plant_density_per_cell = pj.value("plant_density", plant_density_per_cell);
                plant_density_variance = pj.value("plant_density_var", plant_density_variance);
            }
        }
    } catch (...) {}
}

void AdvancedSpawner::deletePreset(const std::string& name, bool is_animal) {
    if (name.empty() || name == "Custom (No Preset)") return;

    nlohmann::json j;
    std::ifstream f_in("presets.json");
    if (f_in.is_open()) {
        try {
            f_in >> j;
        } catch (...) {}
        f_in.close();
    }

    j.erase(name);

    std::ofstream f_out("presets.json");
    if (f_out.is_open()) {
        f_out << j.dump(4);
    }

    loadPresets();

    (is_animal ? current_preset_idx_animal : current_preset_idx_plant) = 0; // Назад к "Custom"
}

std::vector<int> AdvancedSpawner::collectBrushCells(int width, int height) const {
    std::vector<int> cells;

    if (brush_mode == 0) { // Single Cell
        cells.push_back(target_y * width + target_x);
    } 
    else if (brush_mode == 1) { // Circle Area (Toroidal)
        int r_int = std::ceil(radius);
        for (int dy = -r_int; dy <= r_int; ++dy) {
            for (int dx = -r_int; dx <= r_int; ++dx) {
                // Тороидальное евклидово расстояние
                if (dx*dx + dy*dy <= radius * radius) {
                    int gx = (target_x + dx) % width; if (gx < 0) gx += width;
                    int gy = (target_y + dy) % height; if (gy < 0) gy += height;
                    cells.push_back(gy * width + gx);
                }
            }
        }
    } 
    else if (brush_mode == 2) { // Rectangle Area (Toroidal & Rotated)
        float max_dim = std::max(rect_width, rect_height);
        int r_int = std::ceil(max_dim * 0.7071f); // Радиус описанной окружности для безопасной выборки
        
        float cos_r = std::cos(-rotation);
        float sin_r = std::sin(-rotation);

        for (int dy = -r_int; dy <= r_int; ++dy) {
            for (int dx = -r_int; dx <= r_int; ++dx) {
                // Обратный поворот вектора смещения
                float rx = dx * cos_r - dy * sin_r;
                float ry = dx * sin_r + dy * cos_r;

                if (std::abs(rx) <= rect_width * 0.5f && std::abs(ry) <= rect_height * 0.5f) {
                    int gx = (target_x + dx) % width; if (gx < 0) gx += width;
                    int gy = (target_y + dy) % height; if (gy < 0) gy += height;
                    cells.push_back(gy * width + gx);
                }
            }
        }
    } 
    else { // Global World
        cells.resize(width * height);
        std::iota(cells.begin(), cells.end(), 0);
    }

    // Удаляем дубликаты, если кисть перекрывает весь мир и зацикливается сама на себе
    std::sort(cells.begin(), cells.end());
    cells.erase(std::unique(cells.begin(), cells.end()), cells.end());

    return cells;
}

void AdvancedSpawner::generateSpawns(
    Simulation& sim,
    std::queue<std::function<void()>>& actionQueue,
    std::mutex& actionMutex,
    bool is_animal
) {
    std::vector<int> candidates = collectBrushCells(sim.getWidth(), sim.getHeight());
    if (candidates.empty()) return;

    // Пакетные параметры
    int count = spawn_quantity;
    bool is_dense = (distribution_mode == 1) && (brush_mode == 1 || brush_mode == 2);
    bool overwrite = overwrite_existing;

    Genes base_genes = is_animal ? animal_base_genes : plant_base_genes;
    bool enable_var = is_animal ? animal_enable_variance : plant_enable_variance;
    float var_spread = is_animal ? animal_variance_spread : plant_variance_spread;
    int var_type = is_animal ? animal_distribution_type : plant_distribution_type;

    int p_density = plant_density_per_cell;
    int p_variance = plant_density_variance;

    // Кисть и цель тоже снимаем по значению ДО постановки в очередь: колбэк может
    // выполниться на другом тике/потоке уже после того, как пользователь подвинет
    // слайдер брюша или кликнет по другой точке карты - захват `this` читал бы уже
    // изменившиеся живые поля вместо параметров, с которыми пользователь нажал Spawn.
    int c_target_x = target_x;
    int c_target_y = target_y;
    int c_brush_mode = brush_mode;
    float c_radius = radius;
    float c_rotation = rotation;
    float c_rect_width = rect_width;
    float c_rect_height = rect_height;

    // Публикуем результат спавна для статус-строки в render(): запрос "в полёте",
    // пока лямбда не отработает в очереди симуляции
    last_spawn_requested = count;
    last_spawn_was_animal = is_animal;
    last_spawn_result.store(SPAWN_RESULT_PENDING);
    std::atomic<int>* result_out = &last_spawn_result;

    // Создаем единственный безопасный лямбда-коллбек для выполнения в ядре симуляции
    std::lock_guard<std::mutex> lock(actionMutex);
    actionQueue.push([&sim, candidates, count, is_dense, overwrite, base_genes, enable_var, var_spread, var_type,
                       p_density, p_variance, is_animal, result_out,
                       c_target_x, c_target_y, c_brush_mode, c_radius, c_rotation, c_rect_width, c_rect_height]() {
        std::mt19937 rng(std::random_device{}());
        int placed = 0; // Сколько организмов реально попало в клетки (а не пропущено из-за занятости)

        auto mutate_genes_fn = [&](const Genes& base) -> Genes {
            if (!enable_var || var_spread <= 0.0f) return base;
            Genes mutated = base;
            for (int g_idx = 0; g_idx < static_cast<int>(GeneId::Count); ++g_idx) {
                GeneId id = static_cast<GeneId>(g_idx);
                float min_v = getGeneMin(id);
                float max_v = getGeneMax(id);
                // var_spread - это доля от диапазона гена, а не абсолютное значение.
                // Иначе один и тот же spread=0.15 сильно раскидывает гены с диапазоном
                // 0..1 (Sight, Smell, DietBias...), но почти незаметен на Size (0.1..10) -
                // тот же 0.15 составляет там лишь ~1.5% диапазона.
                float scaled_spread = var_spread * (max_v - min_v);
                float val = base[id];
                if (var_type == 0) { // Uniform
                    float offset = ((float)rng() / rng.max() * 2.0f - 1.0f) * scaled_spread;
                    val += offset;
                } else { // Gaussian
                    std::normal_distribution<float> dist(0.0f, scaled_spread * 0.5f);
                    val += dist(rng);
                }
                mutated[id] = std::clamp(val, min_v, max_v);
            }
            return mutated;
        };

        if (is_dense) {
            // Режим "Dense Cluster": гауссово распределение координат спавна вокруг центра
            int width = sim.getWidth();
            int height = sim.getHeight();
            float sigma = (c_brush_mode == 1) ? c_radius / 3.0f : std::max(c_rect_width, c_rect_height) / 3.0f;
            std::normal_distribution<float> coord_dist(0.0f, sigma);

            for (int i = 0; i < count; ++i) {
                // Пытаемся сгенерировать точку внутри нашей кисти
                int gx = c_target_x, gy = c_target_y;
                int retries = 10;
                bool valid = false;

                while (retries-- > 0) {
                    float dx = coord_dist(rng);
                    float dy = coord_dist(rng);

                    // Если прямоугольная кисть - поворачиваем вектор для фильтрации формы
                    if (c_brush_mode == 2) {
                        float cos_r = std::cos(-c_rotation);
                        float sin_r = std::sin(-c_rotation);
                        float rx = dx * cos_r - dy * sin_r;
                        float ry = dx * sin_r + dy * cos_r;
                        if (std::abs(rx) > c_rect_width * 0.5f || std::abs(ry) > c_rect_height * 0.5f) continue;
                    } else if (c_brush_mode == 1) { // Круг
                        if (dx*dx + dy*dy > c_radius * c_radius) continue;
                    }

                    gx = (c_target_x + static_cast<int>(std::round(dx))) % width; if (gx < 0) gx += width;
                    gy = (c_target_y + static_cast<int>(std::round(dy))) % height; if (gy < 0) gy += height;
                    valid = true;
                    break;
                }

                if (!valid) {
                    // Если промахнулись много раз, берем случайного кандидата из кисти
                    int idx = candidates[rng() % candidates.size()];
                    gx = idx % width;
                    gy = idx / width;
                }

                Genes mutated = mutate_genes_fn(base_genes);
                if (is_animal) {
                    // spawnAnimalAt тихо пропускает занятую клетку, если overwrite=false -
                    // проверяем сами, чтобы честно посчитать реально размещённых животных
                    if (overwrite || !sim.getGrid()[gy * width + gx].animal.alive) placed++;
                    sim.spawnAnimalAt(gx, gy, mutated, overwrite);
                } else {
                    int p_cnt = std::max(1, p_density + static_cast<int>(rng() % (2 * p_variance + 1)) - p_variance);
                    sim.spawnPlantAt(gx, gy, mutated, p_cnt, overwrite);
                    placed++; // spawnPlantAt всегда добавляет/заменяет плотность, отказа не бывает
                }
            }
        }
        else {
            // Режим "Uniform Scatter": равномерный разброс по кандидатам кисти
            std::vector<int> active_candidates = candidates;
            std::shuffle(active_candidates.begin(), active_candidates.end(), rng);

            int spawned_count = 0;
            size_t cand_idx = 0;

            while (spawned_count < count && !active_candidates.empty()) {
                int cell_idx = active_candidates[cand_idx % active_candidates.size()];
                int gx = cell_idx % sim.getWidth();
                int gy = cell_idx / sim.getWidth();

                Genes mutated = mutate_genes_fn(base_genes);
                if (is_animal) {
                    if (overwrite || !sim.getGrid()[cell_idx].animal.alive) placed++;
                    sim.spawnAnimalAt(gx, gy, mutated, overwrite);
                } else {
                    int p_cnt = std::max(1, p_density + static_cast<int>(rng() % (2 * p_variance + 1)) - p_variance);
                    sim.spawnPlantAt(gx, gy, mutated, p_cnt, overwrite);
                    placed++;
                }

                spawned_count++;
                cand_idx++;

                // Если кандидатов меньше, чем количество спавна, и мы не можем перезаписать - выходим
                if (cand_idx >= active_candidates.size()) {
                    if (!overwrite) break; // Заполнили все доступные клетки без перезаписи
                    // Если перезапись разрешена - крутимся по кругу дальше
                }
            }
        }

        result_out->store(placed);
    });
}

void AdvancedSpawner::drawGeneSlider(const std::string& name, GeneId id, Genes& genes) {
    float min_v = getGeneMin(id);
    float max_v = getGeneMax(id);
    ImGui::PushID(name.c_str());
    ImGui::TextUnformatted(name.c_str());

    ImGui::SameLine(ImGui::GetWindowWidth() - 230.0f);
    ImGui::PushItemWidth(130.0f);

    // Скрываем текст внутри ползунка
    ImGui::SliderFloat("##slider", &genes[id], min_v, max_v, "");
    ImGui::PopItemWidth();

    ImGui::SameLine();
    ImGui::PushItemWidth(60.0f);
    if (ImGui::InputFloat("##input", &genes[id], 0.0f, 0.0f, "%.2f")) {
        genes[id] = std::clamp(genes[id], min_v, max_v);
    }
    ImGui::PopItemWidth();
    ImGui::PopID();
}

std::string AdvancedSpawner::spawnStatusText(bool is_animal) const {
    // Статус относится к последнему запущенному спавну - на другой вкладке его не показываем,
    // иначе результат спавна животных выглядел бы отчётом о спавне растений и наоборот
    if (last_spawn_was_animal != is_animal) return "";

    int res = last_spawn_result.load();
    if (res == SPAWN_RESULT_IDLE) return "";
    if (res == SPAWN_RESULT_PENDING) return "Spawning...";

    char buf[96];
    if (res < last_spawn_requested) {
        snprintf(buf, sizeof(buf), "Placed %d / %d (cells occupied)", res, last_spawn_requested);
    } else {
        snprintf(buf, sizeof(buf), "Placed %d / %d organisms", res, last_spawn_requested);
    }
    return buf;
}

void AdvancedSpawner::drawSpawnStatusOverlay(bool is_animal) {
    std::string status = spawnStatusText(is_animal);
    if (status.empty()) return;

    // ImGui::GetItemRect* берёт прямоугольник последнего отрисованного виджета -
    // здесь это ровно только что нарисованная кнопка SPAWN
    ImVec2 btn_min = ImGui::GetItemRectMin();
    ImVec2 btn_max = ImGui::GetItemRectMax();
    ImVec2 text_size = ImGui::CalcTextSize(status.c_str());
    ImVec2 text_pos(
        btn_min.x + (btn_max.x - btn_min.x - text_size.x) * 0.5f,
        btn_max.y - text_size.y - 4.0f
    );

    // Красный - хорошо читается поверх синего фона обеих кнопок Spawn и явно
    // выделяется на фоне белого заголовка кнопки строкой выше
    ImGui::GetWindowDrawList()->AddText(text_pos, IM_COL32(255, 70, 70, 255), status.c_str());
}

void AdvancedSpawner::updateRadarPreview(const Simulation& sim, bool is_animal) {
    std::map<std::string, GeneStats> preview_stats;
    Genes base = is_animal ? animal_base_genes : plant_base_genes;
    bool enable_var = is_animal ? animal_enable_variance : plant_enable_variance;
    float spread = is_animal ? animal_variance_spread : plant_variance_spread;
    int dist_type = is_animal ? animal_distribution_type : plant_distribution_type;

    const std::vector<std::string> stat_keys = {
        "02. Size", "03. Speed", "04. Power", "08. Sight", "09. Smell", "10. Social Bias", "11. Altruism", "01. Diet (0=H, 1=C)"
    };
    const std::vector<GeneId> axis_gene_ids = {
        GeneId::Size, GeneId::Speed, GeneId::Power, GeneId::Sight, GeneId::Smell, GeneId::SocialBias, GeneId::Altruism, GeneId::DietBias
    };

    for (int i = 0; i < 8; ++i) {
        GeneId id = axis_gene_ids[i];
        float min_v = getGeneMin(id);
        float max_v = getGeneMax(id);
        float val = base[id];

        GeneStats stats;
        stats.median = val;

        if (enable_var && spread > 0.0f) {
            // Тот же масштаб по диапазону гена, что и в generateSpawns/mutate_genes_fn -
            // иначе превью радар-диаграммы будет врать про фактический разброс при спавне
            float scaled_spread = spread * (max_v - min_v);
            if (dist_type == 0) { // Uniform
                stats.min_val = std::clamp(val - scaled_spread, min_v, max_v);
                stats.max_val = std::clamp(val + scaled_spread, min_v, max_v);
            } else { // Gaussian
                stats.min_val = std::clamp(val - 2.0f * (scaled_spread * 0.5f), min_v, max_v); // 95% интервал
                stats.max_val = std::clamp(val + 2.0f * (scaled_spread * 0.5f), min_v, max_v);
            }
        } else {
            stats.min_val = val;
            stats.max_val = val;
        }
        preview_stats[stat_keys[i]] = stats;
    }

    Animal dummy_preview_animal;
    dummy_preview_animal.id = 0; // Означает виртуальный прицел
    dummy_preview_animal.alive = true;
    dummy_preview_animal.genes = base;

    preview_chart.drawContent(sim, preview_stats, &dummy_preview_animal, 180.0f, true);
}

void AdvancedSpawner::render(
    Simulation& sim,
    std::queue<std::function<void()>>& actionQueue,
    std::mutex& actionMutex,
    unsigned int gridTexture,
    const std::vector<Cell>& guiGrid,
    int guiGridWidth,
    int guiGridHeight,
    int selected_x,
    int selected_y,
    bool has_selected_cell,
    bool& show_window
) {
    if (!show_window) return;

    if (!initialized) {
        // Радиус круговой кисти по умолчанию - 20% ширины карты, а не фиксированное число
        // клеток, иначе на большой карте (например 500x500 из config.json) кисть по
        // умолчанию покрывала бы ничтожную долю мира
        radius = std::max(1.0f, sim.getWidth() * 0.2f);
        backup_state = getSpawnerState();
        history.clear();
        initialized = true;
    }

    // Круг не может быть шире самой карты по меньшей стороне (иначе тороидальные копии
    // кисти начинают перекрывать друг друга ещё до реального охвата всего мира)
    float max_radius = std::max(1.0f, std::min(sim.getWidth(), sim.getHeight()) * 0.5f);

    // Делаем снимок оригинального состояния строго ДО начала каких-либо изменений на текущем кадре
    SpawnerState pre_frame_state = getSpawnerState();

    // Устанавливаем комфортный фиксированный размер окна
    ImGui::SetNextWindowSize(ImVec2(800, 560), ImGuiCond_FirstUseEver);
    
    // Полностью отключаем полосы прокрутки у главного окна спавнера
    ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    
    if (!ImGui::Begin("Advanced Spawning Sandbox Tool", &show_window, window_flags)) {
        ImGui::End();
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
    bool ctrl = io.KeyCtrl;

    // Рендерим жесткую табличную сетку для изоляции колонок по горизонтали
    if (ImGui::BeginTable("spawner_layout_table", 2, ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("LeftCol", ImGuiTableColumnFlags_WidthFixed, 310.0f); // Фиксированная ширина левой колонки
        ImGui::TableSetupColumn("RightCol", ImGuiTableColumnFlags_WidthStretch);     // Правая тянется во всю ширь
        ImGui::TableNextRow();

        // ==========================================================
        // ПРАВАЯ КОЛОНКА (Столбец 1): НАСТРОЙКИ ГЕНЕТИКИ, ПРЕСЕТЫ И ТАБЫ.
        // Рендерится ПЕРВОЙ, чтобы к моменту отрисовки левой колонки уже знать,
        // какая вкладка (Animal/Plant) активна - для радар-диаграммы там внизу.
        // ==========================================================
        ImGui::TableSetColumnIndex(1);

        // Ровно один из двух табов активен и выставит своё значение ниже в этом же кадре.
        bool active_tab_is_animal = true;

        if (ImGui::BeginTabBar("SpawnerTabs")) {
            // --- ВКЛАДКА ЖИВОТНЫХ ---
            if (ImGui::BeginTabItem("Animals Spawner")) {
                active_tab_is_animal = true;
                // Заворачиваем весь контент настройки во вместительный скроллируемый child-фрейм
                ImGui::BeginChild("AnimalGeneticsScroll", ImVec2(0, -45), true, ImGuiWindowFlags_AlwaysVerticalScrollbar);

                // Пресеты (только для животных - список отфильтрован по типу)
                ImGui::Text("Saved Presets:");
                std::vector<const char*> preset_names_c;
                for (const auto& name : preset_names_animal) preset_names_c.push_back(name.c_str());

                if (ImGui::Combo("Preset", &current_preset_idx_animal, preset_names_c.data(), static_cast<int>(preset_names_c.size()))) {
                    applyPreset(preset_names_animal[current_preset_idx_animal]);
                }

                ImGui::PushItemWidth(120);
                ImGui::InputText("New Name", save_preset_name_buf, IM_ARRAYSIZE(save_preset_name_buf));
                ImGui::PopItemWidth();
                ImGui::SameLine();
                if (ImGui::Button("Save Preset") && strlen(save_preset_name_buf) > 0) {
                    savePreset(save_preset_name_buf, true);
                    memset(save_preset_name_buf, 0, sizeof(save_preset_name_buf));
                }
                ImGui::SameLine();
                ImGui::BeginDisabled(current_preset_idx_animal == 0);
                if (ImGui::Button("Delete Preset")) {
                    deletePreset(preset_names_animal[current_preset_idx_animal], true);
                }
                ImGui::EndDisabled();

                ImGui::Separator();

                // Клонирование из выделенной клетки. Сверяемся с guiGridWidth/guiGridHeight
                // (реальный размер переданного guiGrid), а не с живым sim.getWidth()/getHeight() -
                // тот может уже отражать новый размер после restart() на потоке симуляции, пока
                // guiGrid ещё не подтянул соответствующий снимок, и индексация вылетит за границы
                if (has_selected_cell && selected_x >= 0 && selected_x < guiGridWidth && selected_y >= 0 && selected_y < guiGridHeight) {
                    const Cell& cell = guiGrid[selected_y * guiGridWidth + selected_x];
                    if (cell.animal.alive) {
                        if (ImGui::Button("Clone Selected Animal Genome")) {
                            animal_base_genes = cell.animal.genes;
                            current_preset_idx_animal = 0; // Переводим в кастомный режим
                        }
                    } else {
                        ImGui::TextDisabled("Select an animal on main grid to clone.");
                    }
                } else {
                    ImGui::TextDisabled("Select an animal on main grid to clone.");
                }

                ImGui::Separator();

                // Слайдеры генов
                ImGui::Text("Base Genome (DNA):");
                drawGeneSlider("Size (Mass/Size)", GeneId::Size, animal_base_genes);
                drawGeneSlider("Speed (Locomotion)", GeneId::Speed, animal_base_genes);
                drawGeneSlider("Power (Combat)", GeneId::Power, animal_base_genes);
                drawGeneSlider("Threshold (Reproduction)", GeneId::Threshold, animal_base_genes);
                drawGeneSlider("Mutability (Mutation)", GeneId::Mutability, animal_base_genes);
                drawGeneSlider("Diet Bias (0=Herb, 1=Carn)", GeneId::DietBias, animal_base_genes);
                drawGeneSlider("Impulsivity (Behavior)", GeneId::Impulsivity, animal_base_genes);
                drawGeneSlider("Sight Range (Vision)", GeneId::Sight, animal_base_genes);
                drawGeneSlider("Smell Range (Scent)", GeneId::Smell, animal_base_genes);
                drawGeneSlider("Social Bias (Herd)", GeneId::SocialBias, animal_base_genes);
                drawGeneSlider("Altruism (Sharing)", GeneId::Altruism, animal_base_genes);

                ImGui::Separator();

                // Разброс генов
                ImGui::Checkbox("Enable Genetic Variance", &animal_enable_variance);
                if (animal_enable_variance) {
                    ImGui::SliderFloat("Variance Spread", &animal_variance_spread, 0.01f, 0.5f, "%.3f");
                    const char* var_types[] = { "Uniform Spread (Flat)", "Gaussian Spread (Bell)" };
                    ImGui::Combo("Mutation Curve", &animal_distribution_type, var_types, IM_ARRAYSIZE(var_types));
                }

                ImGui::Separator();

                // METABOLIC PREDICTOR DASHBOARD (Чистый английский для избежания багов кодировки MSVC)
                ImGui::Text("Metabolic Predictor (Survival Test):");
                {
                    float size = animal_base_genes.size;
                    float speed = animal_base_genes.speed;

                    // Считаем через реальные формулы симуляции (Simulation.cpp), а не их
                    // ручную копию - иначе предиктор незаметно разъедется с боевым балансом
                    // при следующей настройке констант метаболизма/шага.
                    Animal probe;
                    probe.genes = animal_base_genes;
                    probe.actual_size = size; // спавнится сразу взрослой особью, как spawnAnimalAt

                    float base_metabolism = getMetabolicRate(probe);

                    probe.energy = 1e6f;
                    deductMoveEnergy(probe, speed, sim);
                    float step_cost = 1e6f - probe.energy;

                    float active_drain = base_metabolism + speed * step_cost;
                    float max_energy = size * 10.0f;
                    float survival_ticks = base_metabolism > 0.0f ? max_energy / base_metabolism : 0.0f;

                    ImGui::Text(" - Base Metabolic Cost (Resting): %.3f E/tick", base_metabolism);
                    ImGui::Text(" - Active Drag Cost (Step):      %.3f E/step (Chance: %.1f%%)", step_cost, speed * 100.0f);
                    ImGui::Text(" - Total Expected Drain (Active): %.3f E/tick", active_drain);
                    ImGui::Text(" - Maximum Energy Tank (Stomach): %.1f E", max_energy);
                    ImGui::Text(" - Starvation Lifespan (Starve):   %.1f ticks", survival_ticks);
                    ImGui::Text(" - Attack Damage (Dealt):          %.2f | HP Threshold (Max Damage): %.2f", animal_base_genes.power * size, size * 0.8f);

                    ImGui::Text("Survival Rating: ");
                    ImGui::SameLine();
                    if (active_drain < 1.0f) {
                        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.2f, 1.0f), "EXTREMELY SUSTAINED (Eco-Monk)");
                    } else if (active_drain < 2.5f) {
                        ImGui::TextColored(ImVec4(0.9f, 1.0f, 0.2f, 1.0f), "VIABLE (Balanced)");
                    } else {
                        ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "EXTREME DRAIN (Extinction Vector!)");
                    }
                }

                ImGui::EndChild(); // Закрываем AnimalGeneticsScroll

                ImGui::Separator();

                // КНОПКА СПАВНА (Жёстко закреплена внизу вкладки и никогда не уплывает).
                // Тот же синий тон, что и у кнопки растений - единый акцент для Spawn на
                // обеих вкладках; статус последнего спавна дорисовывается прямо поверх
                // кнопки второй строкой (см. ниже), а не отдельным виджетом под ней -
                // тот обрезался, т.к. под кнопкой не было зарезервировано места
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.32f, 0.45f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.0f, 0.42f, 0.55f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                if (ImGui::Button("SPAWN CUSTOM ANIMALS", ImVec2(-1, 44))) {
                    generateSpawns(sim, actionQueue, actionMutex, true);
                }
                ImGui::PopStyleColor(3);
                drawSpawnStatusOverlay(true);

                ImGui::EndTabItem();
            }

            // --- ВКЛАДКА РАСТЕНИЙ ---
            if (ImGui::BeginTabItem("Plants Spawner")) {
                active_tab_is_animal = false;
                // Заворачиваем весь контент настройки во вместительный скроллируемый child-фрейм
                ImGui::BeginChild("PlantGeneticsScroll", ImVec2(0, -45), true, ImGuiWindowFlags_AlwaysVerticalScrollbar);

                // Пресеты растений (список отфильтрован по типу)
                ImGui::Text("Saved Presets:");
                std::vector<const char*> preset_names_c;
                for (const auto& name : preset_names_plant) preset_names_c.push_back(name.c_str());

                if (ImGui::Combo("Preset", &current_preset_idx_plant, preset_names_c.data(), static_cast<int>(preset_names_c.size()))) {
                    applyPreset(preset_names_plant[current_preset_idx_plant]);
                }

                ImGui::PushItemWidth(120);
                ImGui::InputText("New Name", save_preset_name_buf, IM_ARRAYSIZE(save_preset_name_buf));
                ImGui::PopItemWidth();
                ImGui::SameLine();
                if (ImGui::Button("Save Preset") && strlen(save_preset_name_buf) > 0) {
                    savePreset(save_preset_name_buf, false);
                    memset(save_preset_name_buf, 0, sizeof(save_preset_name_buf));
                }
                ImGui::SameLine();
                ImGui::BeginDisabled(current_preset_idx_plant == 0);
                if (ImGui::Button("Delete Preset")) {
                    deletePreset(preset_names_plant[current_preset_idx_plant], false);
                }
                ImGui::EndDisabled();

                ImGui::Separator();

                // Слайдеры генов растений
                ImGui::Text("Base Genome (DNA):");
                drawGeneSlider("Size (Wood Volume)", GeneId::Size, plant_base_genes);
                drawGeneSlider("Power (Thorns/Hardness)", GeneId::Power, plant_base_genes);
                drawGeneSlider("Threshold (Growth/Sprout)", GeneId::Threshold, plant_base_genes);
                drawGeneSlider("Mutability (Mutation)", GeneId::Mutability, plant_base_genes);

                ImGui::Separator();

                // Настройки плотности кустов
                ImGui::Text("Plant Density Settings (Density):");
                ImGui::SliderInt("Density per Cell", &plant_density_per_cell, 1, 100);
                ImGui::SliderInt("Density Variance", &plant_density_variance, 0, 10);

                ImGui::Separator();

                // Разброс генов растений
                ImGui::Checkbox("Enable Genetic Variance", &plant_enable_variance);
                if (plant_enable_variance) {
                    ImGui::SliderFloat("Variance Spread", &plant_variance_spread, 0.01f, 0.5f, "%.3f");
                    const char* var_types[] = { "Uniform Spread (Flat)", "Gaussian Spread (Bell)" };
                    ImGui::Combo("Mutation Curve", &plant_distribution_type, var_types, IM_ARRAYSIZE(var_types));
                }

                ImGui::EndChild(); // Закрываем PlantGeneticsScroll

                ImGui::Separator();

                // КНОПКА СПАВНА РАСТЕНИЙ (Жёстко закреплена внизу вкладки и никогда не уплывает).
                // См. комментарий у кнопки животных про статус поверх кнопки
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.32f, 0.45f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.0f, 0.42f, 0.55f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                if (ImGui::Button("SPAWN CUSTOM PLANTS", ImVec2(-1, 44))) {
                    generateSpawns(sim, actionQueue, actionMutex, false);
                }
                ImGui::PopStyleColor(3);
                drawSpawnStatusOverlay(false);

                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }

        // ==========================================================
        // ЛЕВАЯ КОЛОНКА (Столбец 0): МИНИ-КАРТА, КИСТИ И РАДАР-ДИАГРАММА.
        // Один непрерывный проход по колонке - ImGui::TableSetColumnIndex сбрасывает
        // курсор в начало столбца при каждом обращении, поэтому радар-диаграмма
        // раньше (при повторном заходе в колонку 0) наслаивалась поверх карты.
        // ==========================================================
        ImGui::TableSetColumnIndex(0);

        ImGui::Text("Position & Area Selection:");
        ImGui::Separator();

        ImVec2 map_size(256, 256);
        ImVec2 map_pos_min = ImGui::GetCursorScreenPos();
        
        // Рисуем текстуру мира
        ImGui::Image((void*)(intptr_t)gridTexture, map_size);

        ImDrawList* draw_list = ImGui::GetWindowDrawList();

        // Считываем мышь на мини-карте
        if (ImGui::IsItemHovered()) {
            ImVec2 mouse_pos = ImGui::GetMousePos();
            float norm_x = (mouse_pos.x - map_pos_min.x) / map_size.x;
            float norm_y = (mouse_pos.y - map_pos_min.y) / map_size.y;
            
            int cell_x = std::clamp(static_cast<int>(norm_x * sim.getWidth()), 0, sim.getWidth() - 1);
            int cell_y = std::clamp(static_cast<int>(norm_y * sim.getHeight()), 0, sim.getHeight() - 1);

            if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                // Начало жеста клика/перетаскивания - фиксируем состояние ДО правки,
                // чтобы весь жест целиком (а не каждый его кадр) стал одним шагом Undo
                if (!map_target_dragging) {
                    map_target_drag_backup = pre_frame_state;
                    map_target_dragging = true;
                }
                target_x = cell_x;
                target_y = cell_y;
            }

            // Обработка прокрутки колесика для изменения кисти.
            // Тоже не идёт через виджет ImGui, поэтому фиксируем шаг истории вручную,
            // сравнивая состояние до/после - иначе Ctrl+Z не видит эти изменения вовсе
            float wheel = ImGui::GetIO().MouseWheel;
            if (wheel != 0.0f) {
                SpawnerState before_wheel = getSpawnerState();
                if (ImGui::GetIO().KeyCtrl) {
                    if (brush_mode == 2) { // Вращение прямоугольника
                        rotation += wheel * 0.1f;
                        if (rotation > 3.14159265f) rotation -= 2.0f * 3.14159265f;
                        if (rotation < -3.14159265f) rotation += 2.0f * 3.14159265f;
                    }
                } else if (ImGui::GetIO().KeyShift) {
                    if (brush_mode == 2) { // Высота прямоугольника
                        rect_height = std::clamp(rect_height + wheel, 1.0f, 100.0f);
                    }
                } else {
                    if (brush_mode == 1) { // : Радиус круга
                        radius = std::clamp(radius + wheel, 1.0f, max_radius);
                    } else if (brush_mode == 2) { // Ширина прямоугольника
                        rect_width = std::clamp(rect_width + wheel, 1.0f, 100.0f);
                    }
                }
                if (!(getSpawnerState() == before_wheel)) {
                    history.push(before_wheel);
                }
            }
        }

        // Координаты прицела в пикселях мини-карты
        float target_pixel_x = map_pos_min.x + (static_cast<float>(target_x) / sim.getWidth()) * map_size.x;
        float target_pixel_y = map_pos_min.y + (static_cast<float>(target_y) / sim.getHeight()) * map_size.y;

        // Контрастный маркер: ядовитая розовая линия поверх чёрного "гало" почти той же
        // толщины - в отличие от одноцветного оверлея, это остаётся видимым на любом фоне
        // мини-карты (зелень растений, синева воды/тепловых карт, тёмный грунт и т.д.)
        const uint32_t BRUSH_COLOR_MAIN = IM_COL32(255, 32, 220, 255);
        const uint32_t BRUSH_COLOR_GHOST = IM_COL32(255, 32, 220, 140);
        const uint32_t BRUSH_COLOR_HALO = IM_COL32(0, 0, 0, 200);
        auto drawContrastLine = [&](ImVec2 a, ImVec2 b, uint32_t col, float thickness) {
            draw_list->AddLine(a, b, BRUSH_COLOR_HALO, thickness + 2.0f);
            draw_list->AddLine(a, b, col, thickness);
        };
        auto drawContrastCircle = [&](ImVec2 center, float r, uint32_t col, float thickness) {
            draw_list->AddCircle(center, r, BRUSH_COLOR_HALO, 32, thickness + 2.0f);
            draw_list->AddCircle(center, r, col, 32, thickness);
        };
        auto drawContrastRect = [&](ImVec2 a, ImVec2 b, uint32_t col, float thickness) {
            draw_list->AddRect(a, b, BRUSH_COLOR_HALO, 0.0f, 0, thickness + 2.0f);
            draw_list->AddRect(a, b, col, 0.0f, 0, thickness);
        };

        // Рисуем перекрестие через всю карту
        drawContrastLine(ImVec2(map_pos_min.x, target_pixel_y), ImVec2(map_pos_min.x + map_size.x, target_pixel_y), BRUSH_COLOR_GHOST, 1.0f);
        drawContrastLine(ImVec2(target_pixel_x, map_pos_min.y), ImVec2(target_pixel_x, map_pos_min.y + map_size.y), BRUSH_COLOR_GHOST, 1.0f);

        float cell_w = map_size.x / sim.getWidth();
        float cell_h = map_size.y / sim.getHeight();

        // Отрисовка контуров кисти (с тороидальным дублированием)
        if (brush_mode == 0) { // Single Cell
            drawContrastRect(
                ImVec2(target_pixel_x, target_pixel_y),
                ImVec2(target_pixel_x + cell_w, target_pixel_y + cell_h),
                BRUSH_COLOR_MAIN, 2.0f
            );
        }
        else if (brush_mode == 1) { // Circle
            float screen_r = radius * cell_w;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    uint32_t col = (dx == 0 && dy == 0) ? BRUSH_COLOR_MAIN : BRUSH_COLOR_GHOST;
                    float thickness = (dx == 0 && dy == 0) ? 2.0f : 1.0f;
                    drawContrastCircle(
                        ImVec2(target_pixel_x + dx * map_size.x, target_pixel_y + dy * map_size.y),
                        screen_r, col, thickness
                    );
                }
            }
        }
        else if (brush_mode == 2) { // Rectangle
            float w_half = rect_width * 0.5f;
            float h_half = rect_height * 0.5f;
            ImVec2 corners[4] = {
                ImVec2(-w_half, -h_half),
                ImVec2(w_half, -h_half),
                ImVec2(w_half, h_half),
                ImVec2(-w_half, h_half)
            };

            auto getRotated = [&](ImVec2 local_c, float ox, float oy) -> ImVec2 {
                float rx = local_c.x * std::cos(rotation) - local_c.y * std::sin(rotation);
                float ry = local_c.x * std::sin(rotation) + local_c.y * std::cos(rotation);
                return ImVec2(target_pixel_x + rx * cell_w + ox, target_pixel_y + ry * cell_h + oy);
            };

            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    uint32_t col = (dx == 0 && dy == 0) ? BRUSH_COLOR_MAIN : BRUSH_COLOR_GHOST;
                    float thickness = (dx == 0 && dy == 0) ? 2.0f : 1.0f;
                    float ox = dx * map_size.x;
                    float oy = dy * map_size.y;

                    ImVec2 sc1 = getRotated(corners[0], ox, oy);
                    ImVec2 sc2 = getRotated(corners[1], ox, oy);
                    ImVec2 sc3 = getRotated(corners[2], ox, oy);
                    ImVec2 sc4 = getRotated(corners[3], ox, oy);

                    drawContrastLine(sc1, sc2, col, thickness);
                    drawContrastLine(sc2, sc3, col, thickness);
                    drawContrastLine(sc3, sc4, col, thickness);
                    drawContrastLine(sc4, sc1, col, thickness);
                }
            }
        }

        // Контролы под картой
        ImGui::PushItemWidth(100);
        ImGui::DragInt("Coord X", &target_x, 0.5f, 0, sim.getWidth() - 1);
        ImGui::SameLine();
        ImGui::DragInt("Coord Y", &target_y, 0.5f, 0, sim.getHeight() - 1);
        ImGui::PopItemWidth();

        const char* brush_types[] = { "Single Cell", "Circle Area", "Rectangle Area", "Global World" };
        ImGui::Combo("Brush Mode", &brush_mode, brush_types, IM_ARRAYSIZE(brush_types));

        if (brush_mode == 1) {
            ImGui::SliderFloat("Radius", &radius, 1.0f, max_radius, "%.1f cells");
            ImGui::TextDisabled("Scroll: Radius");
        } else if (brush_mode == 2) {
            ImGui::SliderFloat("Width", &rect_width, 1.0f, 100.0f, "%.1f");
            ImGui::SliderFloat("Height", &rect_height, 1.0f, 100.0f, "%.1f");
            ImGui::SliderAngle("Rotation", &rotation, -180.0f, 180.0f);
            ImGui::TextDisabled("Scroll: Width | Shift+Scroll: Height | Ctrl+Scroll: Rotate");
        }

        ImGui::Separator();
        ImGui::Text("Placement options:");
        ImGui::SliderInt("Quantity", &spawn_quantity, 1, 1000);

        const char* dist_modes[] = { "Uniform Scatter (Even)", "Dense Cluster (Gaussian)" };
        ImGui::Combo("Layout Style", &distribution_mode, dist_modes, IM_ARRAYSIZE(dist_modes));

        ImGui::Checkbox("Overwrite existing organisms", &overwrite_existing);

        ImGui::Separator();
        ImGui::Text("Expected Genetic Footprint:");
        updateRadarPreview(sim, active_tab_is_animal);

        ImGui::EndTable(); // Безупречное завершение табличного макета!
    }

    // Завершение жеста клика/перетаскивания прицела по мини-карте: фиксируем
    // его как один шаг Undo целиком, а не по кадру, как только кнопка мыши отпущена
    if (map_target_dragging && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        if (!(getSpawnerState() == map_target_drag_backup)) {
            history.push(map_target_drag_backup);
        }
        map_target_dragging = false;
    }

    // Сквозной трекинг транзакций изменений на основе GetActiveID() в самом конце кадра.
    // Выполняется после всех виджетов, гарантируя 100% точность бэкапов ДО начала правок кадра!
    ImGuiID current_active_id = ImGui::GetActiveID();
    if (current_active_id != last_active_id) {
        if (last_active_id != 0) {
            // Пользователь закончил редактирование предыдущего элемента (или переключился)
            // Заносим его бэкап (оригинальное состояние до редактирования) в историю отмены
            history.push(backup_state);
        }
        if (current_active_id != 0) {
            // Пользователь активировал новый элемент. Сохраняем пре-кадровое состояние ДО изменений в качестве бэкапа
            backup_state = pre_frame_state;
        }
        last_active_id = current_active_id;
    }

    // Сквозная обработка горячих клавиш отмены/повтора (Ctrl-Z / Ctrl-Y).
    // Перенесена в самый конец кадра (перед End), чтобы IsWindowFocused гарантированно срабатывал
    // для любого кликнутого или выделенного элемента внутри окна, включая заголовок и фон!
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
        static bool z_was_down = false;
        bool z_down = ctrl && ImGui::IsKeyDown(ImGuiKey_Z);
        if (z_down && !z_was_down) {
            if (last_active_id != 0) {
                // Если пользователь находится в процессе редактирования ползунка,
                // отменяем текущее перетаскивание и возвращаем оригинальный бэкап
                setSpawnerState(backup_state);
                last_active_id = 0;
                ImGui::ClearActiveID(); // Насильно сбрасываем активность ImGui
            } else {
                // Обычный откат стабильных сохраненных шагов
                setSpawnerState(history.undo(getSpawnerState()));
                backup_state = getSpawnerState();
                ImGui::ClearActiveID(); // Принудительно очищаем фокус с полей ввода, чтобы они не затирали значение своим буфером
            }
        }
        z_was_down = z_down;

        static bool y_was_down = false;
        bool y_down = ctrl && ImGui::IsKeyDown(ImGuiKey_Y);
        if (y_down && !y_was_down) {
            if (last_active_id == 0) { // Запрещаем повтор во время активного перетаскивания
                setSpawnerState(history.redo(getSpawnerState()));
                backup_state = getSpawnerState();
                ImGui::ClearActiveID(); // Принудительно очищаем фокус
            }
        }
        y_was_down = y_down;
    }

    ImGui::End();
}
