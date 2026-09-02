#pragma once
#include "Agent.h"
#include "Simulation.h"
#include "imgui.h"
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>

class GeneRadarChart {
private:
    const Animal* selected_animal = nullptr;
    bool show_world_stats = true;
    bool show_selected_animal = true;

    // Список названий осей в октаграмме
    const std::vector<std::string> axis_labels = {
        "Size", "Speed", "Power", "Sight", "Smell", "Social", "Altruism", "Diet"
    };

    // Список GeneId, соответствующих каждой из 8 осей
    const std::vector<GeneId> axis_gene_ids = {
        GeneId::Size, GeneId::Speed, GeneId::Power, GeneId::Sight, GeneId::Smell, GeneId::SocialBias, GeneId::Altruism, GeneId::DietBias
    };

    // Служебная функция для нормализации значений генов с учетом их реального физического диапазона [Min, Max]
    float getNormalizedValue(GeneId id, float val) const {
        float min_v = getGeneMin(id);
        float max_v = getGeneMax(id);
        if (max_v <= min_v) return 0.0f;
        return std::clamp((val - min_v) / (max_v - min_v), 0.0f, 1.0f);
    }

    // Служебная функция для преобразования полярных координат в экранные
    ImVec2 getAxisPos(ImVec2 center, float radius, int axis_idx, float value) const {
        // Делим окружность на 8 равных частей (шаг 45 градусов или pi/4)
        // Вычитаем pi/2, чтобы первая ось (Size) указывала строго вверх
        float angle = axis_idx * (2.0f * 3.14159265f / 8.0f) - (3.14159265f / 2.0f);
        return ImVec2(
            center.x + std::cos(angle) * radius * value,
            center.y + std::sin(angle) * radius * value
        );
    }

public:
    GeneRadarChart() = default;

    // Публичное API управления
    void setSelectedAnimal(const Animal* a) {
        selected_animal = a;
    }

    void setShowWorldStats(bool show) {
        show_world_stats = show;
    }

    void setShowSelectedAnimal(bool show) {
        show_selected_animal = show;
    }

    // Вспомогательный метод для отрисовки самого графика на любом ImDrawList (например, внутри кастомных окон)
    void drawContent(const Simulation& sim, const std::map<std::string, GeneStats>& stats, const Animal* animal_to_draw, float chart_size, bool draw_world_stats) {
        ImDrawList* draw_list = ImGui::GetWindowDrawList();
        ImVec2 start_pos = ImGui::GetCursorScreenPos();
        
        // Смещаем курсор ImGui вниз на величину графика, чтобы зарезервировать место
        ImGui::Dummy(ImVec2(chart_size, chart_size));

        // Центр и радиус
        ImVec2 center(start_pos.x + chart_size * 0.5f, start_pos.y + chart_size * 0.5f);
        float max_radius = chart_size * 0.35f; // Оставляем 15% места по краям для подписей

        // 1. Рисуем фоновую паутину (Grid Web)
        // Рисуем концентрические 8-угольники на уровнях 0.25, 0.50, 0.75, 1.00
        const std::vector<float> grid_levels = { 0.25f, 0.50f, 0.75f, 1.00f };
        for (float lvl : grid_levels) {
            for (int i = 0; i < 8; ++i) {
                ImVec2 p1 = getAxisPos(center, max_radius, i, lvl);
                ImVec2 p2 = getAxisPos(center, max_radius, (i + 1) % 8, lvl);
                draw_list->AddLine(p1, p2, IM_COL32(100, 100, 100, 70), 1.0f);
            }
        }

        // Рисуем радиальные лучи осей от центра к вершинам 1.0
        for (int i = 0; i < 8; ++i) {
            ImVec2 p_end = getAxisPos(center, max_radius, i, 1.0f);
            draw_list->AddLine(center, p_end, IM_COL32(100, 100, 100, 90), 1.0f);
            
            // Подписываем оси чуть дальше вершины (на уровне 1.15)
            ImVec2 p_label = getAxisPos(center, max_radius, i, 1.18f);
            std::string label = axis_labels[i];
            ImVec2 label_size = ImGui::CalcTextSize(label.c_str());
            
            // Корректируем координаты текста, чтобы он центрировался относительно вершины
            draw_list->AddText(
                ImVec2(p_label.x - label_size.x * 0.5f, p_label.y - label_size.y * 0.5f),
                IM_COL32(230, 230, 230, 255),
                label.c_str()
            );
        }

        // Извлекаем мировые статы
        // Соответствие ключей в мапе статистики глобальным осям
        const std::vector<std::string> stat_keys = {
            "02. Size", "03. Speed", "04. Power", "08. Sight", "09. Smell", "10. Social Bias", "11. Altruism", "01. Diet (0=H, 1=C)"
        };

        // 2. Рисуем статистику (если включено и есть данные)
        if (draw_world_stats && !stats.empty()) {
            std::vector<ImVec2> min_poly(8);
            std::vector<ImVec2> max_poly(8);
            std::vector<ImVec2> med_poly(8);

            for (int i = 0; i < 8; ++i) {
                float min_val = 0.0f, med_val = 0.0f, max_val = 0.0f;
                auto it = stats.find(stat_keys[i]);
                if (it != stats.end()) {
                    // Нормализуем значения в соответствии со штрих-диапазоном гена!
                    min_val = getNormalizedValue(axis_gene_ids[i], it->second.min_val);
                    med_val = getNormalizedValue(axis_gene_ids[i], it->second.median);
                    max_val = getNormalizedValue(axis_gene_ids[i], it->second.max_val);
                }
                
                min_poly[i] = getAxisPos(center, max_radius, i, min_val);
                med_poly[i] = getAxisPos(center, max_radius, i, med_val);
                max_poly[i] = getAxisPos(center, max_radius, i, max_val);
            }

            // Рисуем медианный заполненный полигон как веер треугольников из центра (Triangle Fan),
            // так как радарный график часто является вогнутым (concave), что ломает триангуляцию стандартного AddConvexPolyFilled!
            for (int i = 0; i < 8; ++i) {
                draw_list->AddTriangleFilled(center, med_poly[i], med_poly[(i + 1) % 8], IM_COL32(0, 255, 100, 45));
            }
            for (int i = 0; i < 8; ++i) {
                draw_list->AddLine(med_poly[i], med_poly[(i + 1) % 8], IM_COL32(0, 255, 100, 160), 1.5f);
            }

            // Рисуем внешний контур максимумов (Red Outline)
            for (int i = 0; i < 8; ++i) {
                draw_list->AddLine(max_poly[i], max_poly[(i + 1) % 8], IM_COL32(255, 60, 60, 200), 1.0f);
            }

            // Рисуем внутренний контур минимумов (Blue Outline)
            for (int i = 0; i < 8; ++i) {
                draw_list->AddLine(min_poly[i], min_poly[(i + 1) % 8], IM_COL32(0, 120, 255, 180), 1.0f);
            }
        }

        // 3. Накладываем профиль особи (Gold Line + Vertices)
        if (animal_to_draw) {
            std::vector<ImVec2> animal_poly(8);
            
            // Нормализуем реальные гены выбранной особи с учетом их реального физического диапазона
            for (int i = 0; i < 8; ++i) {
                float raw_val = animal_to_draw->genes[axis_gene_ids[i]];
                float norm_val = getNormalizedValue(axis_gene_ids[i], raw_val);
                animal_poly[i] = getAxisPos(center, max_radius, i, norm_val);
            }

            // Рисуем золотой контур
            for (int i = 0; i < 8; ++i) {
                draw_list->AddLine(animal_poly[i], animal_poly[(i + 1) % 8], IM_COL32(255, 215, 0, 255), 2.5f);
            }

            // Рисуем маленькие светящиеся кружки на золотых вершинах
            for (int i = 0; i < 8; ++i) {
                draw_list->AddCircleFilled(animal_poly[i], 4.0f, IM_COL32(255, 215, 0, 255));
                draw_list->AddCircle(animal_poly[i], 4.0f, IM_COL32(0, 0, 0, 255), 0, 1.0f); // Черный контур для контраста
            }
        }

        // Маленькая подпись легенды внизу графика
        ImGui::SetCursorScreenPos(ImVec2(start_pos.x, start_pos.y + chart_size + 10.0f));
        ImGui::TextColored(ImVec4(1.0f, 0.25f, 0.25f, 1.0f), "--- Max");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "--- Median/Mean");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.1f, 0.5f, 1.0f, 1.0f), "--- Min");
        if (animal_to_draw) {
            ImGui::SameLine();
            if (animal_to_draw->id != 0) {
                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.0f, 1.0f), "--- Selected (ID:%u)", animal_to_draw->id);
            } else {
                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.0f, 1.0f), "--- Target Profile");
            }
        }
    }

    // Главная функция отрисовки виджета
    void draw(const Simulation& sim, const std::map<std::string, GeneStats>& globalStats) {
        ImGui::Begin("Global Gene Octagram");

        // Чекбоксы управления режимами отображения вверху окна
        ImGui::Checkbox("Show World Stats (Min/Med/Max)", &show_world_stats);
        ImGui::SameLine();
        ImGui::Checkbox("Show Selected Animal (Gold)", &show_selected_animal);

        ImGui::Separator();

        // Резервируем квадратную область для рисования графика
        ImVec2 size = ImGui::GetContentRegionAvail();
        float chart_size = std::min(size.x, size.y);
        
        if (chart_size < 100.0f) {
            chart_size = 200.0f; // Дефолтный размер если окно свернуто
        }

        drawContent(sim, globalStats, (show_selected_animal && selected_animal && selected_animal->alive) ? selected_animal : nullptr, chart_size, show_world_stats);

        ImGui::End();
    }
};
