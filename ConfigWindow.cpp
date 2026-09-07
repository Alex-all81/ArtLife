#include "ConfigWindow.h"
#include "imgui.h"
#include "imgui_internal.h"
#include <fstream>
#include <nlohmann/json.hpp>
#include <algorithm>

ConfigWindow::ConfigWindow() {
}

ConfigWindow::~ConfigWindow() {
}

void ConfigWindow::drawConfigItem(const std::string& label, float& value, float min_val, float max_v, const std::string& desc, bool is_float) {
    ImGui::PushID(label.c_str());
    ImGui::TextUnformatted(label.c_str());
    
    // Align: slider starts at 245px from right, input box at 105px from right
    ImGui::SameLine(ImGui::GetWindowWidth() - 245.0f);
    ImGui::PushItemWidth(130.0f);
    
    // Blank format "" hides redundant value text inside slider
    ImGui::SliderFloat("##val", &value, min_val, max_v, "");
    ImGui::PopItemWidth();
    
    ImGui::SameLine();
    ImGui::PushItemWidth(65.0f);
    if (ImGui::InputFloat("##input", &value, 0.0f, 0.0f, "%.3f")) {
        value = std::clamp(value, min_val, max_v);
    }
    ImGui::PopItemWidth();
    
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s\n\nMin: %.3f | Max: %.3f", desc.c_str(), min_val, max_v);
    }
    ImGui::PopID();
}

void ConfigWindow::drawConfigItem(const std::string& label, int& value, int min_val, int max_v, const std::string& desc) {
    ImGui::PushID(label.c_str());
    ImGui::TextUnformatted(label.c_str());
    
    ImGui::SameLine(ImGui::GetWindowWidth() - 245.0f);
    ImGui::PushItemWidth(130.0f);
    
    // Скрываем текст внутри ползунка
    ImGui::SliderInt("##val", &value, min_val, max_v, "");
    ImGui::PopItemWidth();
    
    ImGui::SameLine();
    ImGui::PushItemWidth(65.0f);
    if (ImGui::InputInt("##input", &value, 0, 0)) {
        value = std::clamp(value, min_val, max_v);
    }
    ImGui::PopItemWidth();
    
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s\n\nMin: %d | Max: %d", desc.c_str(), min_val, max_v);
    }
    ImGui::PopID();
}

void ConfigWindow::drawConfigItem(const std::string& label, bool& value, const std::string& desc) {
    ImGui::PushID(label.c_str());
    ImGui::TextUnformatted(label.c_str());
    ImGui::SameLine(ImGui::GetWindowWidth() - 245.0f);
    ImGui::Checkbox("##val", &value);
    
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", desc.c_str());
    }
    ImGui::PopID();
}

void ConfigWindow::applyConfig(
    Simulation& sim,
    std::queue<std::function<void()>>& actionQueue,
    std::mutex& actionMutex,
    bool alsoRestart
) {
    // Пишем в файл конфигурации ТЕКУЩЕГО экземпляра - не в общий config.json
    // (для этого есть отдельная кнопка "Save as Default")
    ui_config.saveToFile(sim.getConfigPath());

    std::lock_guard<std::mutex> lock(actionMutex);
    if (alsoRestart) {
        std::string path = sim.getConfigPath();
        actionQueue.push([&sim, path]() {
            sim.restart(path);
        });
    } else {
        WorldConfig conf = ui_config;
        actionQueue.push([&sim, conf]() {
            sim.config = conf;
        });
    }

    backup_state = ui_config;
}

void ConfigWindow::render(
    Simulation& sim,
    std::queue<std::function<void()>>& actionQueue,
    std::mutex& actionMutex,
    bool& show_window
) {
    if (!show_window) {
        was_visible = false;
        return;
    }

    if (!was_visible) {
        // Окно только что (пере)открылось - подтягиваем актуальный sim.config,
        // а не то, что могло остаться в ui_config с прошлого открытия панели
        ui_config = sim.config;
        backup_state = ui_config;
        history.clear();
        was_visible = true;
    }

    // Делаем снимок оригинального состояния строго ДО начала каких-либо изменений на текущем кадре
    WorldConfig pre_frame_state = ui_config;

    ImGui::SetNextWindowSize(ImVec2(520, 540), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("World Configuration Panel", &show_window, ImGuiWindowFlags_NoCollapse)) {
        ImGui::End();
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
    bool ctrl = io.KeyCtrl;

    // Резервируем место под ДВА ряда кнопок снизу (Cancel/OK/Apply/Apply&Restart
    // и Save as Default/Save As/Load from File) - иначе они обрезаются снизу окна
    ImGui::BeginChild("SettingsScrollRegion", ImVec2(0, -145), true);

    // ==========================================================
    // SECTION 1: GRID & INITIALIZATION (Reset Required)
    // ==========================================================
    if (ImGui::CollapsingHeader("Grid & Starting Population (Restart Required)")) {
        ImGui::Indent();
        ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.0f, 1.0f),
            "Plain Apply/OK will NOT resize the running world.\nUse \"Apply and Restart\" (or Restart) for these fields to take effect.");
        ImGui::Separator();
        drawConfigItem("Grid Width", ui_config.grid_width, 16, 512,
            "The horizontal width of the 2D world grid.\nNote: Modifying this requires starting a new simulation!");
        drawConfigItem("Grid Height", ui_config.grid_height, 16, 512, 
            "The vertical height of the 2D world grid.\nNote: Modifying this requires starting a new simulation!");
        drawConfigItem("Initial Animals", ui_config.initial_animals, 0, 5000, 
            "The initial animal population spawned on a new simulation restart.");
        drawConfigItem("Initial Plants", ui_config.initial_plants, 0, 10000, 
            "The initial plants density patches spawned on a new simulation restart.");
        drawConfigItem("Initial Herbivore Ratio", ui_config.initial_herbivore_ratio, 0.0f, 1.0f, 
            "The fraction of herbivores vs carnivores spawned during initial startup.\n1.0 = all herbivores, 0.0 = all carnivores.");
        ImGui::Unindent();
    }

    // ==========================================================
    // SECTION 2: ENVIRONMENT & CLIMATE
    // ==========================================================
    if (ImGui::CollapsingHeader("Environment & Climate Settings")) {
        ImGui::Indent();
        drawConfigItem("Base Sunlight", ui_config.sunlight_base, 0.1f, 5.0f, 
            "The baseline sunlight intensity. Higher values boost plant growth and photosynthesis rate across all cells.");
        drawConfigItem("Enable Seasons", ui_config.seasons_enabled, 
            "Toggles sinusoidal seasonal sunlight oscillations over time (representing winter/summer cycles).");
        if (ui_config.seasons_enabled) {
            drawConfigItem("Seasons Period", ui_config.seasons_period, 100, 10000, 
                "The duration (in ticks) of one complete seasonal winter-summer cycle.");
            drawConfigItem("Min Sunlight", ui_config.min_sunlight, 0.0f, 2.0f, 
                "The minimum sunlight limit during seasonal winter peaks.");
            drawConfigItem("Max Sunlight", ui_config.max_sunlight, 0.5f, 5.0f, 
                "The maximum sunlight limit during seasonal summer peaks.");
        }
        drawConfigItem("Fertility Decay", ui_config.fertility_decay, 0.0001f, 0.01f, 
            "The rate at which cell soil fertility decays back to baseline. High fertility accelerates local plant regrowth.");
        ImGui::Unindent();
    }

    // ==========================================================
    // SECTION 3: EVOLUTION & MUTATION
    // ==========================================================
    if (ImGui::CollapsingHeader("Evolution & Mutation Parameters")) {
        ImGui::Indent();
        drawConfigItem("Mutation Step", ui_config.mutation_step, 0.01f, 0.5f, 
            "The maximum percentage offset applied to a gene during minor step mutations during reproduction.");
        drawConfigItem("Replace Factor", ui_config.replace_factor, 0.0f, 0.5f, 
            "The probability of a gene undergoing a complete random replacement instead of minor step mutation.");
        drawConfigItem("Baseline Max Age", ui_config.base_max_age, 50, 1000, 
            "The standard base maximum lifespan (in ticks) of animals. Genetics size modifies this value quadratically.");
        ImGui::Unindent();
    }

    // ==========================================================
    // SECTION 4: PHYSIOLOGICAL CONSTANTS
    // ==========================================================
    if (ImGui::CollapsingHeader("Physiological & Biomechanics Constants")) {
        ImGui::Indent();
        drawConfigItem("Maturation Mult", ui_config.maturation_mult, 1.0f, 50.0f, 
            "Multiplier for juvenile maturation age. Scaled based on genetic size:\nmaturation_age = size * mult + add.");
        drawConfigItem("Maturation Add", ui_config.maturation_add, 1.0f, 100.0f, 
            "Baseline additive ticks before a newborn juvenile animal reaches mature adulthood.");
        drawConfigItem("Lifespan Mult", ui_config.lifespan_mult, 0.0f, 25.0f, 
            "Lifespan boost multiplier for large organisms. Compensates large giants with longer lives:\nboost = size * size * mult.");
        drawConfigItem("Locomotion Drag Mult", ui_config.drag_mult, 0.1f, 10.0f, 
            "Fluid drag resistance coefficient. Scales movement energy cost with animal mass:\ncost = base_cost + size * drag_mult.");
        ImGui::Unindent();
    }

    // ==========================================================
    // SECTION 5: SOCIAL Altruism & Combat
    // ==========================================================
    if (ImGui::CollapsingHeader("Social, Altruism, & Combat Dynamics")) {
        ImGui::Indent();
        drawConfigItem("Cooperation Mult", ui_config.coop_mult, 0.0f, 2.0f, 
            "Combat cooperation multiplier. nearby species of the same clan help block incoming damage or boost attack:\nsynergy_boost = ally_power * socialBias * mult.");
        drawConfigItem("Altruism Threshold", ui_config.altruism_threshold, 0.0f, 1.0f, 
            "Minimum altruism gene value required before an animal consents to share surplus energy with a starving neighbor.");
        drawConfigItem("Parent Altruism Threshold", ui_config.altruism_parent_threshold, 0.1f, 1.0f, 
            "The percentage of maximum energy a parent must possess before agreeing to transfer milk/energy to its child.");
        drawConfigItem("Parent Energy Reserve", ui_config.altruism_parent_reserve, 0.1f, 1.0f, 
            "The reserve fraction of energy a parent forcefully holds onto when sharing, protecting themselves from self-starvation.");
        drawConfigItem("Altruism Transfer Fraction", ui_config.altruism_transfer_mult, 0.05f, 0.8f, 
            "The exact fraction of surplus energy transferred in a single altruistic sharing event.");
        drawConfigItem("Altruism Max Target Satiety", ui_config.altruism_target_threshold, 0.1f, 1.0f, 
            "Maximum satiety of the target receiver. Altruists will stop sharing energy if the target is already reasonably full.");
        drawConfigItem("Child Efficiency Boost", ui_config.child_eff_boost, 0.0f, 1.5f, 
            "Digestion efficiency bonus multiplier for children during growth phases, assisting early survival.");
        ImGui::Unindent();
    }

    // ==========================================================
    // SECTION 6: SYSTEM DIRECTORIES & DISK LOGS
    // ==========================================================
    if (ImGui::CollapsingHeader("Disk Records & Folders")) {
        ImGui::Indent();
        drawConfigItem("Record Interval", ui_config.record_interval, 10, 10000, 
            "The frequency (in ticks) at which global population statistics are dumped to disk.");
        
        ImGui::Text("Records Directory: %s", ui_config.records_dir.c_str());
        ImGui::Text("Saves Directory:   %s", ui_config.saves_dir.c_str());
        ImGui::Unindent();
    }

    ImGui::EndChild(); // SettingsScrollRegion

    ImGui::Separator();

    // ==========================================================
    // ГЛАВНЫЕ ДЕЙСТВИЯ: Cancel / OK / Apply / Apply and Restart
    // ==========================================================
    if (ImGui::Button("Cancel", ImVec2(90, 28))) {
        ui_config = backup_state; // Отбрасываем несохранённые правки
        show_window = false;
    }
    ImGui::SameLine();
    if (ImGui::Button("OK", ImVec2(90, 28))) {
        applyConfig(sim, actionQueue, actionMutex, false);
        show_window = false;
    }
    ImGui::SameLine();
    if (ImGui::Button("Apply", ImVec2(90, 28))) {
        applyConfig(sim, actionQueue, actionMutex, false);
    }
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.5f, 0.25f, 0.0f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.65f, 0.35f, 0.0f, 1.0f));
    if (ImGui::Button("Apply and Restart", ImVec2(150, 28))) {
        applyConfig(sim, actionQueue, actionMutex, true);
    }
    ImGui::PopStyleColor(2);
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(
            "Cancel: discard unsaved changes and close.\n"
            "OK: write + apply to the running simulation, then close.\n"
            "Apply: write + apply, keep this window open.\n"
            "Apply and Restart: also fully restarts the simulation from this file -\n"
            "required for Grid & Starting Population changes to take effect.\n\n"
            "All four write to THIS RUN's own config file:\n%s\n"
            "not to config.json - use \"Save as Default\" below for that.",
            sim.getConfigPath().c_str());
    }

    ImGui::Separator();

    // ==========================================================
    // ФАЙЛОВЫЕ ДЕЙСТВИЯ: Save as Default / Save As / Load from File
    // ==========================================================
    ImGui::Text("File & Config Actions:");

    if (ImGui::Button("Save as Default (config.json)", ImVec2(240, 25))) {
        ui_config.saveToFile("config.json");
    }
    ImGui::SameLine();
    ImGui::TextDisabled("(Overwrites config.json - the template future runs start from)");

    // Load from custom path - только подгружает в редактор выше; чтобы применить
    // загруженное к живой симуляции, нужно нажать Apply/OK/Apply and Restart
    ImGui::PushItemWidth(120);
    ImGui::InputText("##load_file", custom_load_path, sizeof(custom_load_path));
    ImGui::PopItemWidth();
    ImGui::SameLine();
    if (ImGui::Button("Load from File", ImVec2(120, 25))) {
        WorldConfig loaded;
        if (loaded.loadFromFile(custom_load_path)) {
            history.push(backup_state); // Состояние ДО загрузки уходит в историю отмены
            ui_config = loaded;
            backup_state = ui_config;
        }
    }
    ImGui::SameLine();
    ImGui::TextDisabled("(Loads JSON into the editor above - use Apply/OK to make it live)");

    // Save As...
    ImGui::PushItemWidth(120);
    ImGui::InputText("##save_file", custom_save_path, sizeof(custom_save_path));
    ImGui::PopItemWidth();
    ImGui::SameLine();
    if (ImGui::Button("Save As...", ImVec2(100, 25))) {
        ui_config.saveToFile(custom_save_path);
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
    // Помещена в самый конец кадра (перед End), чтобы IsWindowFocused гарантированно срабатывал
    // для любого кликнутого или выделенного элемента внутри окна, включая заголовок и фон!
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
        static bool z_was_down = false;
        bool z_down = ctrl && ImGui::IsKeyDown(ImGuiKey_Z);
        if (z_down && !z_was_down) {
            if (last_active_id != 0) {
                // Если пользователь находится в процессе редактирования ползунка/текста,
                // отменяем текущее перетаскивание и возвращаем оригинальный бэкап
                ui_config = backup_state;
                last_active_id = 0;
                ImGui::ClearActiveID(); // Насильно сбрасываем активность ImGui
            } else {
                // Обычный откат стабильных сохраненных шагов
                ui_config = history.undo(ui_config);
                backup_state = ui_config;
                ImGui::ClearActiveID(); // Принудительно очищаем фокус с полей ввода, чтобы они не затирали значение своим буфером
            }
        }
        z_was_down = z_down;

        static bool y_was_down = false;
        bool y_down = ctrl && ImGui::IsKeyDown(ImGuiKey_Y);
        if (y_down && !y_was_down) {
            if (last_active_id == 0) { // Запрещаем повтор во время активного перетаскивания
                ui_config = history.redo(ui_config);
                backup_state = ui_config;
                ImGui::ClearActiveID(); // Принудительно очищаем фокус
            }
        }
        y_was_down = y_down;
    }

    ImGui::End();
}
