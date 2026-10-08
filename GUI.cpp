#include "GUI.h"
#include "AdvancedSpawner.h"
#include "ConfigWindow.h"
#include <GL/glew.h>
#include <imgui.h>
#include <imgui_impl_sdl2.h>
#include <imgui_impl_opengl3.h>
#include <implot.h>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <sstream>

GUI::GUI(Simulation& sim) : simulation(sim) {
    SDL_Init(SDL_INIT_VIDEO);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    
    std::string title = "ALife Sim " + SIM_VERSION;
    window = SDL_CreateWindow(title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1400, 800, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    gl_context = SDL_GL_CreateContext(window);
    SDL_GL_SetSwapInterval(1); // 1 = включить VSync (ограничение кадров), 0 = снять лимит
    glewInit();
    
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();

    // Настройка контрастного неонового стиля слайдеров для лучшей видимости при перетаскивании
    {
        ImGuiStyle& style = ImGui::GetStyle();
        style.Colors[ImGuiCol_FrameBg] = ImVec4(0.15f, 0.15f, 0.15f, 1.0f);
        style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.25f, 0.25f, 0.25f, 1.0f);
        style.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.08f, 0.30f, 0.25f, 1.0f);   // Глубокий темно-бирюзовый
        style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.10f, 0.65f, 0.50f, 1.0f);         // Яркий изумрудный
        style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.20f, 0.95f, 0.70f, 1.0f);   // Неоновый мятный
    }

    ImGui_ImplSDL2_InitForOpenGL(window, gl_context);
    ImGui_ImplOpenGL3_Init("#version 130");
    
    glGenTextures(1, &gridTexture);
    glBindTexture(GL_TEXTURE_2D, gridTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    pixelBuffer.resize(sim.getWidth() * sim.getHeight());

    snapGrid = simulation.getGrid();
    snapWidth = simulation.getWidth();
    snapHeight = simulation.getHeight();
    initViewHandlers();
    
    spawner = std::make_unique<AdvancedSpawner>();
    configWindow = std::make_unique<ConfigWindow>();

    simRunning = true;
    simThread = std::thread(&GUI::simLoop, this);
}

void GUI::initViewHandlers() {
    viewHandlers.clear();

    auto getDietColor = [](float diet) -> uint32_t {
        uint8_t r, g, b;
        if (diet < 0.5f) {
            float t = diet * 2.0f; 
            r = static_cast<uint8_t>(t * 255.0f);
            g = static_cast<uint8_t>(t * 255.0f);
            b = static_cast<uint8_t>((1.0f - t) * 255.0f);
        } else {
            float t = (diet - 0.5f) * 2.0f; 
            r = 255;
            g = static_cast<uint8_t>((1.0f - t) * 255.0f);
            b = 0;
        }
        return 0xFF000000 | (b << 16) | (g << 8) | r;
    };

    auto getSpeciesColor = [](uint8_t signature) -> uint32_t {
        float h = (signature / 32.0f) * 360.0f;
        float r, g, b;
        ImGui::ColorConvertHSVtoRGB(h / 360.0f, 0.8f, 0.9f, r, g, b);
        return 0xFF000000 | (static_cast<uint8_t>(b * 255) << 16) | (static_cast<uint8_t>(g * 255) << 8) | static_cast<uint8_t>(r * 255);
    };

    // 0. VIEW_CLASSIC
    {
        ViewModeHandler h;
        h.name = "Classic (Both)";
        h.textLegend = "Blue: Herbivore | Yellow: Omnivore | Red: Carnivore\nGreen: Plants (intensity shows density) | Gray: Fertility";
        h.getCellColor = [getDietColor](const Cell& cell, const Simulation&) -> uint32_t {
            if (cell.animal.alive) {
                return getDietColor(cell.animal.genes.dietBias);
            } else if (cell.plant_count > 0) {
                float val = std::pow(static_cast<float>(cell.plant_count) / 255.0f, 0.4f);
                return 0xFF000000 | (static_cast<uint8_t>(val * 255.0f) << 8);
            } else {
                // Выводим фертильность напрямую без умножения на 50, чтобы шкала Classic соответствовала тепловой карте и околонулевая фертильность была тёмной
                int fertility_val = static_cast<int>(cell.fertility);
                uint8_t f = static_cast<uint8_t>(std::clamp(fertility_val, 0, 255));
                return 0xFF000000 | (f << 16) | (f << 8) | f;
            }
        };
        viewHandlers.push_back(h);
    }

    // 1. VIEW_ANIMALS_ONLY
    {
        ViewModeHandler h;
        h.name = "Animals Only";
        h.textLegend = "Blue: Herbivore | Yellow: Omnivore | Red: Carnivore";
        h.getCellColor = [getDietColor](const Cell& cell, const Simulation&) -> uint32_t {
            if (cell.animal.alive) {
                return getDietColor(cell.animal.genes.dietBias);
            }
            return 0xFF000000;
        };
        viewHandlers.push_back(h);
    }

    // 2. VIEW_PLANTS_ONLY & DENSITY
    {
        ViewModeHandler h;
        h.name = "Plants & Density";
        h.hasGradient = true;
        h.textLegend = "Green: Plants (intensity shows density) | Background: Black";
        h.gradientMinLabel = "0 plants";
        h.gradientMaxLabel = "255 plants";
        h.physicalRange = 255.0f;
        
        h.getCellColor = [](const Cell& cell, const Simulation&) -> uint32_t {
            if (cell.plant_count > 0) {
                float val = std::pow(static_cast<float>(cell.plant_count) / 255.0f, 0.4f);
                return 0xFF000000 | (static_cast<uint8_t>(val * 255.0f) << 8);
            } else {
                return 0xFF000000;
            }
        };
        
        h.getHeatmapValue = [](const Cell& cell, const Simulation&) -> float {
            if (cell.plant_count == 0) return -1.0f;
            return (float)cell.plant_count / 255.0f;
        };
        
        h.getColor = [](float val) -> uint32_t {
            float nonLinearVal = std::pow(val, 0.4f);
            return 0xFF000000 | (static_cast<uint8_t>(nonLinearVal * 255.0f) << 8);
        };
        
        h.drawCustomGradient = [](ImDrawList* draw_list, ImVec2 p, float width, float height) {
            float stepW = width / 50.0f;
            for (int i = 0; i < 50; ++i) {
                float norm = i / 49.0f;
                float val = std::pow(norm, 0.4f);
                uint32_t col = 0xFF000000 | (static_cast<uint8_t>(val * 255.0f) << 8);
                draw_list->AddRectFilled(ImVec2(p.x + i * stepW, p.y), ImVec2(p.x + (i + 1) * stepW, p.y + height), col);
            }
        };
        
        h.drawTooltip = [](float val) {
            int count = std::clamp(static_cast<int>(val * 255.0f), 0, 255);
            ImGui::Text("Density: %d plants per cell", count);
        };
        
        viewHandlers.push_back(h);
    }

    auto addHeatmap = [&](const std::string& name, const std::string& minLabel, const std::string& maxLabel, float physRange,
                          std::function<float(const Cell&, const Simulation&)> getVal,
                          std::function<void(float)> tooltipRenderer) {
        ViewModeHandler h;
        h.name = name;
        h.hasGradient = true;
        h.gradientMinLabel = minLabel;
        h.gradientMaxLabel = maxLabel;
        h.physicalRange = physRange;
        h.getHeatmapValue = getVal;
        h.getColor = [this](float val) { return getHeatmapColor(val); };
        h.drawTooltip = tooltipRenderer;
        viewHandlers.push_back(h);
    };

    // 4. VIEW_HEATMAP_ENERGY
    addHeatmap("Heatmap: Energy", "0%", "100%", 100.0f,
        [](const Cell& cell, const Simulation&) {
            if (!cell.animal.alive) return -1.0f;
            return cell.animal.energy / (cell.animal.genes.size * 10.0f);
        },
        [](float val) { ImGui::Text("Value: %.1f %%", val * 100.0f); }
    );

    // 5. VIEW_HEATMAP_FERTILITY
    addHeatmap("Heatmap: Fertility", "0.0", "255.0", 255.0f,
        [](const Cell& cell, const Simulation&) {
            return cell.fertility / 255.0f;
        },
        [](float val) { ImGui::Text("Value: %.2f", val * 255.0f); }
    );

    // 6. VIEW_HEATMAP_AGE
    addHeatmap("Heatmap: Age", "0%", "100%", 100.0f,
        [](const Cell& cell, const Simulation&) {
            if (!cell.animal.alive) return -1.0f;
            return (float)cell.animal.age / (float)cell.animal.max_age;
        },
        [](float val) { ImGui::Text("Value: %.1f %%", val * 100.0f); }
    );

    // 7. VIEW_HEATMAP_DIET
    {
        ViewModeHandler h;
        h.name = "Heatmap: Diet";
        h.hasGradient = true;
        h.gradientMinLabel = "Herbivore";
        h.gradientMaxLabel = "Carnivore";
        h.physicalRange = 1.0f;
        h.getHeatmapValue = [](const Cell& cell, const Simulation&) {
            if (!cell.animal.alive) return -1.0f;
            return cell.animal.genes.dietBias;
        };
        h.getColor = [getDietColor](float val) { return getDietColor(val); };
        h.drawTooltip = [](float val) { ImGui::Text("Value: %.2f", val); };
        viewHandlers.push_back(h);
    }

    // 8. VIEW_HEATMAP_SIZE
    addHeatmap("Heatmap: Size", "0.0", "10.0", 10.0f,
        [](const Cell& cell, const Simulation&) {
            if (!cell.animal.alive) return -1.0f;
            return cell.animal.genes.size / 10.0f;
        },
        [](float val) { ImGui::Text("Value: %.2f", val * 10.0f); }
    );

    // 9. VIEW_HEATMAP_SPEED
    addHeatmap("Heatmap: Speed", "0.0", "1.0", 1.0f,
        [](const Cell& cell, const Simulation&) {
            if (!cell.animal.alive) return -1.0f;
            return cell.animal.genes.speed;
        },
        [](float val) { ImGui::Text("Value: %.2f", val); }
    );

    // 10. VIEW_HEATMAP_POWER
    addHeatmap("Heatmap: Power", "0.0", "2.0", 2.0f,
        [](const Cell& cell, const Simulation&) {
            if (!cell.animal.alive) return -1.0f;
            return cell.animal.genes.power / 2.0f;
        },
        [](float val) { ImGui::Text("Value: %.2f", val * 2.0f); }
    );

    // 11. VIEW_HEATMAP_THRESHOLD
    addHeatmap("Heatmap: Threshold", "0.3", "0.9", 0.6f,
        [](const Cell& cell, const Simulation&) {
            if (!cell.animal.alive) return -1.0f;
            return (cell.animal.genes.threshold - 0.3f) / 0.6f;
        },
        [](float val) { ImGui::Text("Value: %.2f", val * 0.6f + 0.3f); }
    );

    // 12. VIEW_HEATMAP_MUTABILITY
    addHeatmap("Heatmap: Mutability", "0.05", "0.5", 0.45f,
        [](const Cell& cell, const Simulation&) {
            if (!cell.animal.alive) return -1.0f;
            return (cell.animal.genes.mutability - 0.05f) / 0.45f;
        },
        [](float val) { ImGui::Text("Value: %.2f", val * 0.45f + 0.05f); }
    );

    // 13. VIEW_HEATMAP_IMPULSIVITY
    addHeatmap("Heatmap: Impulsivity", "0.0", "1.0", 1.0f,
        [](const Cell& cell, const Simulation&) {
            if (!cell.animal.alive) return -1.0f;
            return cell.animal.genes.impulsivity;
        },
        [](float val) { ImGui::Text("Value: %.2f", val); }
    );

    // 14. VIEW_HEATMAP_SIGHT
    addHeatmap("Heatmap: Sight", "0.0", "1.0", 1.0f,
        [](const Cell& cell, const Simulation&) {
            if (!cell.animal.alive) return -1.0f;
            return cell.animal.genes.sight;
        },
        [](float val) { ImGui::Text("Value: %.2f", val); }
    );

    // 15. VIEW_HEATMAP_SMELL
    addHeatmap("Heatmap: Smell", "0.0", "1.0", 1.0f,
        [](const Cell& cell, const Simulation&) {
            if (!cell.animal.alive) return -1.0f;
            return cell.animal.genes.smell;
        },
        [](float val) { ImGui::Text("Value: %.2f", val); }
    );

    // 16. VIEW_HEATMAP_SOCIAL
    addHeatmap("Heatmap: Social", "-1.0", "1.0", 2.0f,
        [](const Cell& cell, const Simulation&) {
            if (!cell.animal.alive) return -1.0f;
            return (cell.animal.genes.socialBias + 1.0f) / 2.0f;
        },
        [](float val) { ImGui::Text("Value: %.2f", val * 2.0f - 1.0f); }
    );

    // 17. VIEW_HEATMAP_ALTRUISM
    addHeatmap("Heatmap: Altruism", "0.0", "1.0", 1.0f,
        [](const Cell& cell, const Simulation&) {
            if (!cell.animal.alive) return -1.0f;
            return cell.animal.genes.altruism;
        },
        [](float val) { ImGui::Text("Value: %.2f", val); }
    );

    // 18. VIEW_SPECIES
    {
        ViewModeHandler h;
        h.name = "Species/Clans";
        h.hasGradient = true;
        h.textLegend = "Different colors correspond to unique genetic Species/Clans (calculated from Diet, Size and SocialBias)";
        h.gradientMinLabel = "Clan 0";
        h.gradientMaxLabel = "Clan 31";
        
        h.getCellColor = [getSpeciesColor](const Cell& cell, const Simulation&) -> uint32_t {
            if (cell.animal.alive) {
                return getSpeciesColor(cell.animal.species_signature);
            }
            return 0xFF000000;
        };
        
        h.getHeatmapValue = [](const Cell& cell, const Simulation&) -> float {
            if (!cell.animal.alive) return -1.0f;
            return cell.animal.species_signature / 32.0f;
        };
        
        h.getColor = [getSpeciesColor](float val) -> uint32_t {
            int sig = std::clamp(static_cast<int>(val * 32.0f), 0, 31);
            return getSpeciesColor(sig);
        };
        
        h.drawCustomGradient = [getSpeciesColor](ImDrawList* draw_list, ImVec2 p, float width, float height) {
            float stepW = width / 32.0f;
            for (int i = 0; i < 32; ++i) {
                uint32_t col = getSpeciesColor(i);
                draw_list->AddRectFilled(ImVec2(p.x + i * stepW, p.y), ImVec2(p.x + (i + 1) * stepW, p.y + height), col);
            }
        };
        
        h.drawTooltip = [](float val) {
            int sig = std::clamp(static_cast<int>(val * 32.0f), 0, 31);
            int dietBin = (sig >> 3) & 0x3;
            int sizeBin = (sig >> 1) & 0x3;
            int socialBin = sig & 0x1;
            
            ImGui::Text("Clan ID: %d", sig);
            const char* diets[] = {"Herbivore", "Mostly Herbivore", "Mostly Carnivore", "Carnivore"};
            const char* sizes[] = {"Small", "Medium", "Large", "Huge"};
            
            ImGui::Text("Diet Bias: %s", diets[dietBin]);
            ImGui::Text("Size: %s", sizes[sizeBin]);
            ImGui::Text("Social Bias: %s", socialBin ? "Social / Pack" : "Solitary");
        };
        
        viewHandlers.push_back(h);
    }
}

GUI::~GUI() {
    simRunning = false;
    if (simThread.joinable()) {
        simThread.join();
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();
    SDL_GL_DeleteContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();
}

// --- ФОНОВЫЙ ПОТОК РАСЧЕТОВ ЯДРА (С ОЧЕРЕДЬЮ КОМАНД) ---
void GUI::simLoop() {
    lastTPSMeasurementTime = std::chrono::high_resolution_clock::now();
    ticksSinceLastTPS = 0;
    actualTPS = 0.0;

    while (simRunning) {
        if (!isPaused) {
            auto start_time = std::chrono::high_resolution_clock::now();
            
            // 1. БЫСТРАЯ ФАЗА: Выполняем накопившиеся действия от UI
            if(!actionQueue.empty())
			{
                std::lock_guard<std::mutex> lock(actionMutex);
                while (!actionQueue.empty()) {
                    actionQueue.front()(); // Исполняем лямбду
                    actionQueue.pop();
                }
            }

            // 2. ТЯЖЕЛАЯ ФАЗА: Расчет симуляции вообще без мьютексов!
            simulation.update();
            ticksSinceLastTPS++;
            
            // 3. ФАЗА СНИМКА
            if (snapshotRequested) {
                std::lock_guard<std::mutex> snap_lock(snapMutex);
                snapGrid = simulation.getGrid();
                snapTick = simulation.getTick();
                snapWidth = simulation.getWidth();
                snapHeight = simulation.getHeight();
                snapshotRequested = false;
            }

            auto end_time = std::chrono::high_resolution_clock::now();
            std::chrono::duration<double, std::milli> ms_double = end_time - start_time;
            lastTickTimeMs = ms_double.count();             
            
            std::chrono::duration<double> elapsed = end_time - lastTPSMeasurementTime;
            if (elapsed.count() >= 0.5) {
                actualTPS = ticksSinceLastTPS / elapsed.count();
                ticksSinceLastTPS = 0;
                lastTPSMeasurementTime = end_time;
            }
        } else {
            ticksSinceLastTPS = 0;
            actualTPS = 0.0;
            lastTPSMeasurementTime = std::chrono::high_resolution_clock::now();

            // Даже на паузе проверяем очередь, чтобы кнопки мгновенно работали
            bool actions_processed = false;
            {
                std::lock_guard<std::mutex> lock(actionMutex);
                while (!actionQueue.empty()) {
                    actionQueue.front()();
                    actionQueue.pop();
                    actions_processed = true;
                }
            }

            if (actions_processed || snapshotRequested) {
                std::lock_guard<std::mutex> snap_lock(snapMutex);
                snapGrid = simulation.getGrid();
                snapTick = simulation.getTick();
                snapWidth = simulation.getWidth();
                snapHeight = simulation.getHeight();
                snapshotRequested = false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    }
}

void GUI::run() {
    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT) running = false;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        // Обновляем выбранную особь на основе выделенной ячейки. Сверяемся с guiWidth/guiHeight
        // (размер на момент снимка guiGrid), а НЕ с живым simulation.getWidth()/getHeight() -
        // тот может уже отражать больший размер после restart() на потоке симуляции, пока
        // guiGrid ещё не подтянул соответствующий больший снимок, и индексация вылетит за границы
        if (has_selected_cell && selected_x >= 0 && selected_x < guiWidth && selected_y >= 0 && selected_y < guiHeight) {
            const Cell& cell = guiGrid[selected_y * guiWidth + selected_x];
            if (cell.animal.alive) {
                radar_chart.setSelectedAnimal(&cell.animal);
            } else {
                radar_chart.setSelectedAnimal(nullptr);
            }
        } else {
            radar_chart.setSelectedAnimal(nullptr);
        }

        renderImGui();
        renderGeneWindow();
        
        if (show_spawner_tool) {
            spawner->render(simulation, actionQueue, actionMutex, gridTexture, guiGrid, guiWidth, guiHeight, selected_x, selected_y, has_selected_cell, show_spawner_tool);
        }

        // Вызываем render() безусловно (не только пока show_config_window==true) - ConfigWindow
        // сам решает, рисовать ли себя, но ему нужно получить управление и на кадре, когда окно
        // ЗАКРЫВАЕТСЯ, чтобы сбросить свой флаг "было видимо" и подтянуть sim.config заново при
        // следующем открытии. Иначе правки, сделанные через Simulation Control (сезоны, солнце
        // и т.п.), пока эта панель закрыта, не подхватывались бы даже после закрытия/открытия.
        configWindow->render(simulation, actionQueue, actionMutex, show_config_window);
        
        // Отрисовка радарного графика генов (октаграмма)
        radar_chart.draw(simulation, simulation.getGeneStatistics());
        
        renderFileMenu();

        ImGui::Render();
        glViewport(0, 0, (int)ImGui::GetIO().DisplaySize.x, (int)ImGui::GetIO().DisplaySize.y);
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window);
    }
}

uint32_t GUI::getHeatmapColor(float value) {
    uint8_t r = 0, g = 0, b = 0;
    if (value < 0.5f) {
        b = static_cast<uint8_t>((1.0f - value * 2.0f) * 255.0f);
        g = static_cast<uint8_t>(value * 2.0f * 255.0f);
        r = static_cast<uint8_t>((value) * 2.0f * 255.0f);
    } else {
        g = static_cast<uint8_t>((1.0f - (value - 0.5f) * 2.0f) * 255.0f);
        r = 255; 
    }
    return 0xFF000000 | (b << 16) | (g << 8) | r;
}

void GUI::drawLegend() {
    ImGui::Text("Legend:");

    if (currentViewMode < 0 || currentViewMode >= (int)viewHandlers.size()) return;
    const auto& handler = viewHandlers[currentViewMode];

    // Always show the text legend if it exists
    if (!handler.textLegend.empty()) {
        std::stringstream ss(handler.textLegend);
        std::string item;
        while (std::getline(ss, item, '\n')) {
            ImGui::BulletText("%s", item.c_str());
        }
    }

    if (handler.hasGradient) {
        ImGui::Spacing();
        ImGui::Text("%s", handler.gradientMinLabel.c_str());
        ImGui::SameLine();

        ImVec2 p = ImGui::GetCursorScreenPos();
        float width = 300.0f;
        float height = 15.0f;
        ImDrawList* draw_list = ImGui::GetWindowDrawList();

        if (handler.drawCustomGradient) {
            handler.drawCustomGradient(draw_list, p, width, height);
        } else {
            draw_list->AddRectFilledMultiColor(p, ImVec2(p.x + width/2, p.y + height),
                IM_COL32(0, 0, 255, 255), IM_COL32(255, 255, 0, 255),
                IM_COL32(255, 255, 0, 255), IM_COL32(0, 0, 255, 255));

            draw_list->AddRectFilledMultiColor(ImVec2(p.x + width/2, p.y), ImVec2(p.x + width, p.y + height),
                IM_COL32(255, 255, 0, 255), IM_COL32(255, 0, 0, 255),
                IM_COL32(255, 0, 0, 255), IM_COL32(255, 255, 0, 255));
        }

        ImGui::SetCursorScreenPos(p);
        ImGui::InvisibleButton("heatmap_legend", ImVec2(width, height));

        if (ImGui::IsItemHovered()) {
            float mouse_x = ImGui::GetMousePos().x - p.x;
            float normalized_val = std::clamp(mouse_x / width, 0.0f, 1.0f);

            ImGui::BeginTooltip();

            if (handler.drawTooltip) {
                handler.drawTooltip(normalized_val);
            }

            uint32_t col = 0;
            if (handler.getColor) {
                col = handler.getColor(normalized_val);
            }
            ImVec2 col_p = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddRectFilled(col_p, ImVec2(col_p.x + 20, col_p.y + 20), col);
            ImGui::Dummy(ImVec2(20, 20));
            ImGui::Separator();
            if (currentViewMode == VIEW_SPECIES) {
                ImGui::Text("Hold Left Click to isolate this Clan");
            } else if (currentViewMode == VIEW_PLANTS_ONLY) {
                ImGui::Text("Hold Left Click to isolate this Density (+/- %.1f plants)", highlightDeviation * handler.physicalRange);
            } else if (currentViewMode == VIEW_HEATMAP_ENERGY || currentViewMode == VIEW_HEATMAP_AGE) {
                ImGui::Text("Hold Left Click to isolate this value (+/- %.1f%%)", highlightDeviation * handler.physicalRange);
            } else {
                ImGui::Text("Hold Left Click to isolate this value (+/- %.2f)", highlightDeviation * handler.physicalRange);
            }

            if (isHighlighting) {
                if (currentViewMode == VIEW_PLANTS_ONLY) {
                    ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.0f, 1.0f), "Highlighted: %.3f%% of plant cells", currentHighlightPercentage);
                } else if (currentViewMode == VIEW_HEATMAP_FERTILITY) {
                    ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.0f, 1.0f), "Highlighted: %.3f%% of landscape", currentHighlightPercentage);
                } else {
                    ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.0f, 1.0f), "Highlighted: %.3f%% of animals", currentHighlightPercentage);
                }
            }

            ImGui::EndTooltip();

            if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                isHighlighting = true;
                highlightValue = normalized_val;
            } else {
                isHighlighting = false;
            }
        } else if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            isHighlighting = false;
        }

        ImGui::SameLine();
        ImGui::Text("%s", handler.gradientMaxLabel.c_str());
    }
}

static bool SliderThreeHandles(const char* label, float* v_min, float* v_max, float v_curr, float v_min_limit, float v_max_limit) {
    ImGuiIO& io = ImGui::GetIO();
    ImGuiStyle& style = ImGui::GetStyle();
    
    float width = ImGui::CalcItemWidth();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    float height = ImGui::GetFrameHeight();
    
    ImGui::InvisibleButton(label, ImVec2(width, height));
    bool active = ImGui::IsItemActive();
    bool hovered = ImGui::IsItemHovered();
    
    float track_w = width;
    float total_range = v_max_limit - v_min_limit;
    
    auto val_to_x = [&](float val) -> float {
        float norm = std::clamp((val - v_min_limit) / total_range, 0.0f, 1.0f);
        return pos.x + norm * track_w;
    };
    
    auto x_to_val = [&](float x) -> float {
        float norm = std::clamp((x - pos.x) / track_w, 0.0f, 1.0f);
        return v_min_limit + norm * total_range;
    };
    
    static int drag_target = 0; 
    
    if (active) {
        if (io.MouseDown[0]) {
            float mouse_x = io.MousePos.x;
            float new_val = x_to_val(mouse_x);
            if (drag_target == 1) {
                *v_min = std::clamp(new_val, v_min_limit, *v_max - 0.1f);
            } else if (drag_target == 2) {
                *v_max = std::clamp(new_val, *v_min + 0.1f, v_max_limit);
            }
        } else {
            drag_target = 0;
        }
    } else {
        drag_target = 0;
    }
    
    if (hovered && io.MouseClicked[0]) {
        float mouse_x = io.MousePos.x;
        float x_min = val_to_x(*v_min);
        float x_max = val_to_x(*v_max);
        
        if (std::abs(mouse_x - x_min) < std::abs(mouse_x - x_max)) {
            drag_target = 1;
        } else {
            drag_target = 2;
        }
    }
    
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    
    draw_list->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), 
        ImGui::GetColorU32(ImGuiCol_FrameBg), style.FrameRounding);
        
    float x_min = val_to_x(*v_min);
    float x_max = val_to_x(*v_max);
    float x_curr = val_to_x(v_curr);
    
    draw_list->AddRectFilled(ImVec2(x_min, pos.y + 2), ImVec2(x_max, pos.y + height - 2), 
        ImGui::GetColorU32(ImGuiCol_FrameBgActive), style.FrameRounding);
        
    draw_list->AddRectFilled(ImVec2(x_min - 4, pos.y - 2), ImVec2(x_min + 4, pos.y + height + 2), 
        ImGui::GetColorU32(ImGuiCol_SliderGrab), 2.0f);
        
    draw_list->AddRectFilled(ImVec2(x_max - 4, pos.y - 2), ImVec2(x_max + 4, pos.y + height + 2), 
        ImGui::GetColorU32(ImGuiCol_SliderGrab), 2.0f);
        
    draw_list->AddCircleFilled(ImVec2(x_curr, pos.y + height * 0.5f), 7.0f, IM_COL32(255, 255, 0, 255));
    
    ImGui::SameLine();
    ImGui::Text("%s: %.2f .. %.2f (%.2f)", label, *v_min, *v_max, v_curr);
    
    return active;
}

static std::string formatWithSeparators(int value) {
    std::string s = std::to_string(value);
    int start = (value < 0) ? 1 : 0;
    int n = s.length() - 3;
    while (n > start) {
        s.insert(n, "'");
        n -= 3;
    }
    return s;
}

void GUI::renderFileMenu() {
    ImGui::Begin("File & States");

    if (ImGui::Button(isPaused ? "Resume Sim" : "Pause Sim")) isPaused = !isPaused;
    
    if (isPaused) {
        ImGui::SameLine();
        if (ImGui::Button("Step") || ImGui::IsItemActive()) {
            std::lock_guard<std::mutex> lock(actionMutex);
            actionQueue.push([this]() {
                simulation.update();
                snapshotRequested = true;
            });
        }
    }
    
    ImGui::SameLine();
    
    // Передаем действие Restart в ядро через очередь.
    // Перезапускаем из ТЕКУЩЕГО файла конфигурации этого экземпляра (не из общего
    // config.json), иначе правки, сделанные через World Configuration Panel, но
    // ещё не сохранённые как Default, молча терялись бы при обычном Restart.
    if (ImGui::Button("Restart")) {
        {
            std::lock_guard<std::mutex> lock(actionMutex);
            actionQueue.push([this]() {
                simulation.restart(simulation.getConfigPath());
            });
        }
        historyTicks.clear();
        historyAnimals.clear();
        historyHerbivores.clear();
        historyOmnivores.clear();
        historyCarnivores.clear();
        historyPlants.clear();
		geneHistoryCache.clear();
		lastStatTick = -1;
        forceStatsUpdate = true;
        snapshotRequested = true;
    }

    ImGui::Separator();
    ImGui::Text("Load Snapshot (.bin)");
    ImGui::InputText("Path", loadPathBuffer, IM_ARRAYSIZE(loadPathBuffer));
    
    if (ImGui::Button("Load State")) {
        std::string path = loadPathBuffer; // копируем строку для лямбды
        {
            std::lock_guard<std::mutex> lock(actionMutex);
            actionQueue.push([this, path]() {
                simulation.loadSnapshot(path);
            });
        }
        historyTicks.clear();
        historyAnimals.clear();
        historyHerbivores.clear();
        historyOmnivores.clear();
        historyCarnivores.clear();
        historyPlants.clear();
		geneHistoryCache.clear();
		lastStatTick = -1;
        forceStatsUpdate = true;
        snapshotRequested = true;
    }
    ImGui::End();
}

void GUI::renderGeneWindow() {
        ImGui::Begin("Gene Distribution");
    
    int currentTick = guiTick;
    
    if (currentTick - lastStatTick >= 5 || forceStatsUpdate) {
        std::vector<float> diet, size, speed, power, threshold, mutab, impuls, sight, smell, energy, age, social, altru, plant_dens;
        
        {
            for (const auto& cell : guiGrid) {
                if (cell.animal.alive) {
                    const auto& g = cell.animal.genes;
                    diet.push_back(g.dietBias);
                    size.push_back(g.size);
                    speed.push_back(g.speed);
                    power.push_back(g.power);
                    threshold.push_back(g.threshold);
                    mutab.push_back(g.mutability);
                    impuls.push_back(g.impulsivity);
                    sight.push_back(g.sight);
                    smell.push_back(g.smell);
                    social.push_back(g.socialBias);
                    altru.push_back(g.altruism);
                    energy.push_back(cell.animal.energy);
                    age.push_back(static_cast<float>(cell.animal.age));
                }
                if (cell.plant_count > 0) {
                    plant_dens.push_back(static_cast<float>(cell.plant_count));
                }
            }
        }

        auto calc = [](std::vector<float>& vec) -> GeneStats {
            if (vec.empty()) return { 0, 0, 0 };
            std::sort(vec.begin(), vec.end());
            return { vec.front(), vec.back(), vec[vec.size() / 2] };
        };

        geneStatsCache = {
            {"01. Diet (0=H, 1=C)", calc(diet)}, {"02. Size", calc(size)},
            {"03. Speed", calc(speed)},          {"04. Power", calc(power)},
            {"05. Threshold", calc(threshold)},  {"06. Mutability", calc(mutab)},
            {"07. Impulsivity", calc(impuls)},   {"08. Sight", calc(sight)},
            {"09. Smell", calc(smell)},          {"10. Social Bias", calc(social)},
            {"11. Altruism", calc(altru)},      {"~ Energy", calc(energy)},
            {"~ Age", calc(age)},                {"~ Plant Density", calc(plant_dens)}
        };

        // Запись истории для мини-графиков
        for (const auto& [name, stat] : geneStatsCache) {
            auto& hist = geneHistoryCache[name];
            hist.min_vals.push_back(stat.min_val, maxHistory);
            hist.median_vals.push_back(stat.median, maxHistory);
            hist.max_vals.push_back(stat.max_val, maxHistory);
        }

        lastStatTick = currentTick;
        forceStatsUpdate = false;
    }

    // Отрисовка списка с кнопками и мини-графиками
    for (const auto& [name, stat] : geneStatsCache) {
        bool& expanded = genePlotExpanded[name];
        
        // Мини-кнопка [+] или [-]
        if (ImGui::SmallButton(expanded ? (std::string("-##") + name).c_str() : (std::string("+##") + name).c_str())) {
            expanded = !expanded;
        }
        ImGui::SameLine();
        
        // Вывод текста с показателями
        ImGui::Text("%s [ Min: %.2f | Med: %.2f | Max: %.2f ]", name.c_str(), stat.min_val, stat.median, stat.max_val);
        
        // Если раскрыто - рисуем спарклайн (чистый график без осей и легенд)
        if (expanded) {
            auto& hist = geneHistoryCache[name];
            if (!hist.median_vals.data.empty()) {
				
				ImPlot::PushStyleVar(ImPlotStyleVar_FitPadding, ImVec2(0.0f, 0.1f));
                // Высота 50px, ширина -1 (на всё доступное пространство)
                if (ImPlot::BeginPlot((std::string("##plot") + name).c_str(), ImVec2(-1, 50), ImPlotFlags_CanvasOnly | ImPlotFlags_NoInputs)) {
                    ImPlot::SetupAxes(nullptr, nullptr, ImPlotAxisFlags_NoDecorations | ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_NoDecorations | ImPlotAxisFlags_AutoFit);
                    
                    ImPlot::SetNextLineStyle(ImVec4(1.0f, 0.2f, 0.2f, 1.0f)); // Красный (Max)
                    ImPlot::PlotLine("Max", hist.max_vals.get_data(), hist.max_vals.size(), 1.0, 0.0, 0, hist.max_vals.offset);
                    
                    ImPlot::SetNextLineStyle(ImVec4(0.2f, 0.6f, 1.0f, 1.0f)); // Синий (Min)
                    ImPlot::PlotLine("Min", hist.min_vals.get_data(), hist.min_vals.size(), 1.0, 0.0, 0, hist.min_vals.offset);
					
					ImPlot::SetNextLineStyle(ImVec4(1.0f, 1.0f, 0.0f, 1.0f)); // Желтый (Median)
                    ImPlot::PlotLine("Med", hist.median_vals.get_data(), hist.median_vals.size(), 1.0, 0.0, 0, hist.median_vals.offset);

                    
                    ImPlot::EndPlot();
                }
				ImPlot::PopStyleVar();
            }
        }
        ImGui::Separator();
    }

    ImGui::End();
}

void GUI::renderImGui() {
    int currentTick = 0;
    int highlightedCount = 0;
    int herbCount = 0, omniCount = 0, carnCount = 0, plantCount = 0, plantCellsCount = 0, animalCount = 0;
    
    if (currentViewMode < 0 || currentViewMode >= (int)viewHandlers.size()) return;
    const auto& handler = viewHandlers[currentViewMode];

    {
        std::lock_guard<std::mutex> snap_lock(snapMutex);
        guiTick = snapTick;
        guiGrid = snapGrid;
        guiWidth = snapWidth;
        guiHeight = snapHeight;
    }
    
    currentTick = guiTick;
    const auto& grid = guiGrid;

    if (pixelBuffer.size() != grid.size()) {
        pixelBuffer.resize(grid.size());
    }

    for (size_t i = 0; i < grid.size(); ++i) {
            bool hasAnimal = grid[i].animal.alive;
            bool hasPlant = grid[i].plant_count > 0;

            if (hasAnimal) {
                animalCount++;
                float d = grid[i].animal.genes.dietBias;
                if (d < 0.35f) herbCount++;
                else if (d > 0.65f) carnCount++;
                else omniCount++;
            }
            if (hasPlant) {
                plantCellsCount++;
                plantCount += grid[i].plant_count;
            }

            uint32_t color = 0xFF000000;
            bool cellMatchesHighlight = false;

            if (handler.getHeatmapValue) {
                float val = handler.getHeatmapValue(grid[i], simulation);
                if (val >= 0.0f) {
                    if (handler.getColor) {
                        color = handler.getColor(val);
                    }
                    bool matches = false;
                    if (currentViewMode == VIEW_SPECIES) {
                        int targetSig = std::clamp(static_cast<int>(highlightValue * 32.0f), 0, 31);
                        matches = (grid[i].animal.species_signature == targetSig);
                    } else {
                        matches = (std::abs(val - highlightValue) <= highlightDeviation);
                    }
                    if (isHighlighting && matches) {
                        cellMatchesHighlight = true;
                        highlightedCount++;
                    }
                }
            } else if (handler.getCellColor) {
                color = handler.getCellColor(grid[i], simulation);
            }

            bool shouldDim = false;
            if (currentViewMode == VIEW_PLANTS_ONLY) {
                shouldDim = hasPlant;
            } else {
                shouldDim = hasAnimal;
            }

            if (isHighlighting && !cellMatchesHighlight && shouldDim && handler.hasGradient) {
                uint8_t r = (color & 0x000000FF);
                uint8_t g = (color & 0x0000FF00) >> 8;
                uint8_t b = (color & 0x00FF0000) >> 16;
                color = 0xFF000000 | (static_cast<uint8_t>(b * 0.3f) << 16) | (static_cast<uint8_t>(g * 0.3f) << 8) | static_cast<uint8_t>(r * 0.3f);
            }
            pixelBuffer[i] = color;
        }
    snapshotRequested = true; 
	
    int totalCountForHighlight = animalCount;
    if (currentViewMode == VIEW_PLANTS_ONLY) {
        totalCountForHighlight = plantCellsCount;
    } else if (currentViewMode == VIEW_HEATMAP_FERTILITY) {
        totalCountForHighlight = static_cast<int>(grid.size()); // Считаем процент от общей площади ландшафта
    }
    
    if (totalCountForHighlight > 0) {
        currentHighlightPercentage = (static_cast<float>(highlightedCount) / totalCountForHighlight) * 100.0f;
    } else {
        currentHighlightPercentage = 0.0f;
    }

    if (currentTick != lastRecordedTick) {
		// workaround for fix ghost tick value (last tick before restart/load can write to data after data clear)
        if (lastRecordedTick != -1 && (currentTick < lastRecordedTick || currentTick - lastRecordedTick > 1000)) {
            historyTicks.clear();
            historyAnimals.clear();
            historyHerbivores.clear();
            historyOmnivores.clear();
            historyCarnivores.clear();
            historyPlants.clear();
            geneHistoryCache.clear();
            lastStatTick = -1;
        }
        
        lastRecordedTick = currentTick;
        historyTicks.push_back((float)currentTick, maxHistory);
        historyAnimals.push_back((float)animalCount, maxHistory);
        historyHerbivores.push_back((float)herbCount, maxHistory);
        historyOmnivores.push_back((float)omniCount, maxHistory);
        historyCarnivores.push_back((float)carnCount, maxHistory);
        historyPlants.push_back((float)plantCellsCount, maxHistory);
    }

    ImGui::Begin("Simulation Control");
    ImGui::Text("Tick: %s", formatWithSeparators(currentTick).c_str());
    ImGui::SameLine(ImGui::GetWindowWidth() - 36.0f);
    if (ImGui::Button("\xE2\x9A\x99", ImVec2(24, 24))) { // UTF-8 '⚙' gear icon
        show_config_window = !show_config_window;
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Open World Configuration Panel");
    }
    
    float currentFps = ImGui::GetIO().Framerate;
    ImGui::Text("GUI FPS: %.1f (%.2f ms/frame)", currentFps, currentFps > 0.0 ? 1000.0f / currentFps : 0.0);
    
    double coreMs = lastTickTimeMs.load();
    ImGui::Text("Core TPS: %.1f (%.3f ms/tick)", isPaused ? 0.0f : static_cast<float>(actualTPS.load()), coreMs);
    
    if (ImGui::Checkbox("VSync (Limit GUI FPS)", &vsyncEnabled)) {
        SDL_GL_SetSwapInterval(vsyncEnabled ? 1 : 0);
    }
    ImGui::Text("Animals: %s | Plant Cells: %s (avg/cell: %.1f)", 
                formatWithSeparators(animalCount).c_str(), 
                formatWithSeparators(plantCellsCount).c_str(), 
                plantCellsCount > 0 ? (float)plantCount / plantCellsCount : 0.0f);
    if (ImGui::IsItemHovered()) {
        ImGui::BeginTooltip();
        ImGui::Text("Cumulative Animals (all time): %s", formatWithSeparators(simulation.cumulative_animal_count.load()).c_str());
        ImGui::EndTooltip();
    }
    ImGui::Text("Herb: %s | Omni: %s | Carn: %s", 
                formatWithSeparators(herbCount).c_str(), 
                formatWithSeparators(omniCount).c_str(), 
                formatWithSeparators(carnCount).c_str());
    ImGui::Separator();

    const char* viewModes[] = {
        "Classic (Both)", "Animals Only", "Plants & Density",
        "Heatmap: Energy",  "Heatmap: Fertility",  "Heatmap: Age", "Heatmap: Diet", "Heatmap: Size", "Heatmap: Speed",
        "Heatmap: Power", "Heatmap: Threshold", "Heatmap: Mutability", "Heatmap: Impulsivity",
        "Heatmap: Sight", "Heatmap: Smell", "Heatmap: Social", "Heatmap: Altruism", "Species/Clans"
    };
    ImGui::Combo("View Mode", &currentViewMode, viewModes, IM_ARRAYSIZE(viewModes));
    drawLegend();

    ImGui::Separator();
    ImGui::Text("Population Intervention:");
    
    ImGui::PushItemWidth(100);
    ImGui::InputInt("##animals", &animalsToAdd);
    ImGui::PopItemWidth();
    ImGui::SameLine();
    ImGui::PushItemWidth(200);
    
    // Передаем добавление/удаление через очередь
    if (ImGui::Button("Add Animals")) { 
        int c = std::max(1, animalsToAdd);
        {
            std::lock_guard<std::mutex> lock(actionMutex);
            actionQueue.push([this, c]() { simulation.addAnimals(c); });
        }
        forceStatsUpdate = true; 
    }
    ImGui::SameLine();
    if (ImGui::Button("Del Animals")) { 
        int c = std::max(1, animalsToAdd);
        {
            std::lock_guard<std::mutex> lock(actionMutex);
            actionQueue.push([this, c]() { simulation.removeAnimals(c); });
        }
        forceStatsUpdate = true; 
    }
    ImGui::SameLine();
    if (ImGui::Button("Clear Animals")) {
        {
            std::lock_guard<std::mutex> lock(actionMutex);
            actionQueue.push([this]() { simulation.removeAnimals(1000000); });
        }
        forceStatsUpdate = true;
    }

    ImGui::PushItemWidth(100);
    ImGui::InputInt("##plants", &plantsToAdd);
    ImGui::PopItemWidth();
    ImGui::SameLine();
    ImGui::PushItemWidth(200);
    
    if (ImGui::Button("Add Plants")) { 
        int c = std::max(1, plantsToAdd);
        {
            std::lock_guard<std::mutex> lock(actionMutex);
            actionQueue.push([this, c]() { simulation.addPlants(c); });
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Del Plants")) { 
        int c = std::max(1, plantsToAdd);
        {
            std::lock_guard<std::mutex> lock(actionMutex);
            actionQueue.push([this, c]() { simulation.removePlants(c); });
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Clear Plants")) {
        {
            std::lock_guard<std::mutex> lock(actionMutex);
            actionQueue.push([this]() { simulation.removePlants(1000000); });
        }
    }

    ImGui::Separator();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.5f, 0.4f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.0f, 0.7f, 0.5f, 1.0f));
    if (ImGui::Button("Open Advanced Spawning Sandbox", ImVec2(-1, 30))) {
        show_spawner_tool = !show_spawner_tool;
    }
    ImGui::PopStyleColor(2);

    ImGui::Separator();
    ImGui::Text("Environment Settings:");
    
    bool ui_seasons_enabled = simulation.config.seasons_enabled;
    int ui_seasons_period = simulation.config.seasons_period;
    
    if (ImGui::Checkbox("Enable Seasons", &ui_seasons_enabled)) {
        std::lock_guard<std::mutex> lock(actionMutex);
        actionQueue.push([this, ui_seasons_enabled]() {
            simulation.config.seasons_enabled = ui_seasons_enabled;
        });
    }
    ImGui::SameLine();
    ImGui::PushItemWidth(100);
    if (ImGui::InputInt("Period##seasons", &ui_seasons_period)) {
        int val = std::max(10, ui_seasons_period);
        std::lock_guard<std::mutex> lock(actionMutex);
        actionQueue.push([this, val]() { simulation.config.seasons_period = val; });
    }
    ImGui::PopItemWidth();

    if (simulation.config.seasons_enabled) {
        float ui_min_sun = simulation.config.min_sunlight;
        float ui_max_sun = simulation.config.max_sunlight;
        float ui_curr_sun = simulation.config.sunlight_base;
        
        if (SliderThreeHandles("Sunlight", &ui_min_sun, &ui_max_sun, ui_curr_sun, 0.1f, 5.0f)) {
            std::lock_guard<std::mutex> lock(actionMutex);
            actionQueue.push([this, ui_min_sun, ui_max_sun]() {
                simulation.config.min_sunlight = ui_min_sun;
                simulation.config.max_sunlight = ui_max_sun;
            });
        }
    } else {
        // Читаем текущее значение прямо из sim.config каждый кадр (как ui_seasons_enabled
        // выше) - тогда правки, применённые через World Configuration Panel, отражаются
        // здесь сразу же, без отдельной ручной пересинхронизации
        float ui_sunlight = simulation.config.sunlight_base;
        if (ImGui::SliderFloat("Sunlight", &ui_sunlight, 0.1f, 5.0f, "%.2f")) {
            float val = ui_sunlight;
            std::lock_guard<std::mutex> lock(actionMutex);
            actionQueue.push([this, val]() {
                simulation.config.sunlight_base = val;
            });
        }
    }

    float ui_fertility = simulation.config.fertility_decay;
    if (ImGui::SliderFloat("Fertility Decay", &ui_fertility, 0.0001f, 0.01f, "%.4f")) {
        float val = ui_fertility;
        std::lock_guard<std::mutex> lock(actionMutex);
        actionQueue.push([this, val]() { simulation.config.fertility_decay = val; });
    }

    ImGui::Separator();
    ImGui::Text("Mutation Genetics:");

    float ui_mutation = simulation.config.mutation_step;
    if (ImGui::SliderFloat("Mutation Speed (Step)", &ui_mutation, 0.01f, 1.0f, "%.2f")) {
        float val = ui_mutation;
        std::lock_guard<std::mutex> lock(actionMutex);
        actionQueue.push([this, val]() { simulation.config.mutation_step = val; });
    }
    float ui_replace = simulation.config.replace_factor;
    if (ImGui::SliderFloat("Random Replace Factor", &ui_replace, 0.0f, 1.0f, "%.2f")) {
        float val = ui_replace;
        std::lock_guard<std::mutex> lock(actionMutex);
        actionQueue.push([this, val]() { simulation.config.replace_factor = val; });
    }
    ImGui::End();

    ImGui::Begin("World View");
    glBindTexture(GL_TEXTURE_2D, gridTexture);
    // guiWidth/guiHeight - размер, СООТВЕТСТВУЮЩИЙ pixelBuffer (заполнен по guiGrid.size() чуть
    // выше). Живой simulation.getWidth()/getHeight() может уже смениться на потоке симуляции
    // (restart() с другим размером сетки) прежде, чем guiGrid подтянет новый снимок - тогда
    // glTexImage2D читал бы из pixelBuffer больше байт, чем в нём реально есть.
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, guiWidth, guiHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixelBuffer.data());
    
    // Масштабируем картинку под текущий размер окна (а не фиксированные 512x512),
    // сохраняя пропорции сетки мира, чтобы клетки не растягивались в эллипсы при
    // неквадратном окне. Сама текстура по-прежнему грузится в разрешении симуляции
    // (guiWidth x guiHeight) - меняется только размер отрисовки на экране, а его
    // масштабирование GPU делает бесплатно для одного текстурированного квада.
    ImVec2 avail = ImGui::GetContentRegionAvail();
    avail.x = std::max(1.0f, avail.x);
    avail.y = std::max(1.0f, avail.y);
    float aspect = (guiHeight > 0) ? (float)guiWidth / (float)guiHeight : 1.0f;

    ImVec2 imgSize;
    if (avail.x / avail.y > aspect) {
        imgSize.y = avail.y;
        imgSize.x = avail.y * aspect;
    } else {
        imgSize.x = avail.x;
        imgSize.y = avail.x / aspect;
    }

    // Центрируем получившийся прямоугольник внутри доступной области окна
    ImVec2 cursorStart = ImGui::GetCursorPos();
    ImGui::SetCursorPos(ImVec2(
        cursorStart.x + (avail.x - imgSize.x) * 0.5f,
        cursorStart.y + (avail.y - imgSize.y) * 0.5f
    ));

    ImVec2 imgMin = ImGui::GetCursorScreenPos();
    ImGui::Image((void*)(intptr_t)gridTexture, imgSize);
    
    // Рисуем кружок вокруг выбранной особи из династии, если она жива
    if (selected_dynasty_row_id != 0) {
        int tx = -1, ty = -1;
        bool is_alive = false;
        auto local_history = simulation.dynasty_tracker.getHistorySnapshot();
        for (const auto& info : local_history) {
            if (info.id == selected_dynasty_row_id) {
                tx = info.last_x;
                ty = info.last_y;
                is_alive = info.alive;
                break;
            }
        }
        
        if (tx != -1 && ty != -1) {
            float cell_w = imgSize.x / guiWidth;
            float cell_h = imgSize.y / guiHeight;
            ImVec2 center(
                imgMin.x + (tx + 0.5f) * cell_w,
                imgMin.y + (ty + 0.5f) * cell_h
            );
            float radius = std::max(6.0f, cell_w * 2.0f);
            float pulse = 1.0f + 0.25f * std::sin(ImGui::GetTime() * 8.0f);
            
            if (is_alive) {
                // Живые: пульсирующий голубой кружок
                ImGui::GetWindowDrawList()->AddCircle(center, radius * pulse, IM_COL32(0, 255, 255, 255), 16, 2.0f);
                ImGui::GetWindowDrawList()->AddCircleFilled(center, radius * 0.3f, IM_COL32(0, 255, 255, 120));
            } else {
                // Мёртвые: пульсирующий красный/оранжевый кружок на месте гибели
                ImGui::GetWindowDrawList()->AddCircle(center, radius * pulse, IM_COL32(255, 100, 100, 255), 16, 2.0f);
                ImGui::GetWindowDrawList()->AddCircleFilled(center, radius * 0.3f, IM_COL32(255, 100, 100, 100));
            }
        }
    }
    
    if (ImGui::IsItemHovered()) {
        ImVec2 mousePos = ImGui::GetMousePos();
        ImVec2 hoverMin = ImGui::GetItemRectMin();
        ImVec2 hoverSize = ImGui::GetItemRectSize();
        
        int x = static_cast<int>((mousePos.x - hoverMin.x) / hoverSize.x * guiWidth);
        int y = static_cast<int>((mousePos.y - hoverMin.y) / hoverSize.y * guiHeight);

        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            has_selected_cell = true;
            selected_x = x;
            selected_y = y;
        }

        if (x >= 0 && x < guiWidth && y >= 0 && y < guiHeight) {
            const Cell& cell = guiGrid[y * guiWidth + x];
            
            ImGui::BeginTooltip();
            ImGui::Text("Cell: [%d, %d] (Click to Select)", x, y);
            ImGui::Separator();
            ImGui::Text("Fertility: %.3f", cell.fertility);
            ImGui::Text("Carrion: %.2f", cell.carrion);
            ImGui::Text("Plants: %d", cell.plant_count);
            if (cell.plant_count > 0) {
                ImGui::Text(" - Total Plant Energy: %.1f", cell.plant_energy);
                ImGui::Text(" - Plant Genes Power: %.2f", cell.plant_genes.power);
                ImGui::Text(" - Plant Genes Size: %.2f", cell.plant_genes.size);
            }
            
            if (cell.animal.alive) {
                ImGui::Separator();
                ImGui::Text("Animal ID: %u", cell.animal.id);
                ImGui::Text("Age: %d", cell.animal.age);
                ImGui::Text("Energy: %.1f / %.1f", cell.animal.energy, cell.animal.actual_size * 10.0f);
                ImGui::Text("Diet (0=Herb, 1=Carn): %.2f", cell.animal.genes.dietBias);
                ImGui::Text("Size: %.2f | Speed: %.2f | Power: %.2f", cell.animal.genes.size, cell.animal.genes.speed, cell.animal.genes.power);
            }
            ImGui::EndTooltip();
        }
    }
    ImGui::End();

    // --- Окно свойств выбранной ячейки ---
    if (has_selected_cell) {
        ImGui::Begin("Selected Cell Info", &has_selected_cell);
        ImGui::Text("Coordinates: [%d, %d]", selected_x, selected_y);
        ImGui::Separator();
        
        if (selected_x >= 0 && selected_x < guiWidth && selected_y >= 0 && selected_y < guiHeight) {
            const Cell& cell = guiGrid[selected_y * guiWidth + selected_x];
            ImGui::Text("Fertility: %.3f", cell.fertility);
            ImGui::Text("Carrion: %.2f", cell.carrion);
            ImGui::Text("Plants: %d", cell.plant_count);
            if (cell.plant_count > 0) {
                ImGui::Text(" - Total Plant Energy: %.1f", cell.plant_energy);
                ImGui::Text(" - Plant Genes Power: %.2f", cell.plant_genes.power);
                ImGui::Text(" - Plant Genes Size: %.2f", cell.plant_genes.size);
            }
            
            if (cell.animal.alive) {
                ImGui::Separator();
                ImGui::Text("Animal ID: %u", cell.animal.id);
                ImGui::Text("Age: %d / %d", cell.animal.age, cell.animal.max_age);
                ImGui::Text("Energy: %.1f / %.1f", cell.animal.energy, cell.animal.actual_size * 10.0f);
                ImGui::Text("Diet (0=Herb, 1=Carn): %.2f", cell.animal.genes.dietBias);
                ImGui::Text("Size (Gen/Act): %.2f / %.2f", cell.animal.genes.size, cell.animal.actual_size);
                ImGui::Text("Speed: %.2f | Power: %.2f", cell.animal.genes.speed, cell.animal.genes.power);
                ImGui::Text("Social: %.2f | Altruism: %.2f", cell.animal.genes.socialBias, cell.animal.genes.altruism);
                
                ImGui::Separator();
                if (ImGui::Button("Track Animal & Offspring")) {
                    uint32_t aid = cell.animal.id;
                    int sx = selected_x;
                    int sy = selected_y;
                    {
                        std::lock_guard<std::mutex> lock(actionMutex);
                        actionQueue.push([this, aid, sx, sy]() {
                            simulation.setTrackedPatriarch(aid, sx, sy);
                        });
                    }
                    show_tracker_window = true;
                }
            } else {
                ImGui::Separator();
                ImGui::Text("No animal on this cell.");
            }
        }
        ImGui::End();
    }

    // --- Окно наблюдения за династией особи ---
    if (show_tracker_window) {
        auto tracker_history = simulation.dynasty_tracker.getHistorySnapshot();
        uint32_t tracked_animal_id = simulation.dynasty_tracker.getPatriarchId();
        
        ImGui::Begin("Animal Dynasty Tracker", &show_tracker_window);
        if (tracked_animal_id == 0 || tracker_history.empty()) {
            ImGui::Text("No animal is currently tracked.");
        } else {
            ImGui::Text("Tracking Dynasty of Patriarch ID: %u (Recursive descendants)", tracked_animal_id);
            ImGui::SameLine();
            if (ImGui::Button("Copy Table (TSV)")) {
                std::stringstream ss;
                ss << "ID\tParent ID\tBorn (Tick)\tAge\tMax Age\tEnergy\tSize (Gen)\tSize (Act)\tSpeed\tPower\tSight\tSmell\tSocial\tAltruism\tDiet\tClan\tCoords\tStatus\n";
                for (const auto& info : tracker_history) {
                    ss << info.id << "\t"
                       << info.parent_id << "\t"
                       << info.birth_tick << "\t"
                       << info.age << "\t"
                       << info.max_age << "\t"
                       << info.energy << "\t"
                       << info.genes.size << "\t"
                       << info.actual_size << "\t"
                       << info.genes.speed << "\t"
                       << info.genes.power << "\t"
                       << info.genes.sight << "\t"
                       << info.genes.smell << "\t"
                       << info.genes.socialBias << "\t"
                       << info.genes.altruism << "\t"
                       << info.genes.dietBias << "\t"
                       << (int)info.species_signature << "\t"
                       << "[" << info.last_x << ", " << info.last_y << "]\t";
                    if (info.alive) {
                        ss << "Alive\n";
                    } else {
                        if (info.death_reason == DeathReason::STARVATION) ss << "Exhaustion\n";
                        else if (info.death_reason == DeathReason::COMBAT) ss << "Killed\n";
                        else if (info.death_reason == DeathReason::OLD_AGE) ss << "Old Age\n";
                        else ss << "Dead\n";
                    }
                }
                ImGui::SetClipboardText(ss.str().c_str());
            }
            ImGui::Separator();
            
            // Задаем высоту таблицы так, чтобы она заполняла все оставшееся пространство окна (ImVec2(0, -1)), делегируя вертикальный скролл внутреннему скроллбару таблицы
            if (ImGui::BeginTable("DynastyTable", 15, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY, ImVec2(0, -1))) {
                ImGui::TableSetupColumn("ID");
                ImGui::TableSetupColumn("Parent ID");
                ImGui::TableSetupColumn("Born (Tick)");
                ImGui::TableSetupColumn("Age");
                ImGui::TableSetupColumn("Energy");
                ImGui::TableSetupColumn("Size");
                ImGui::TableSetupColumn("Speed");
                ImGui::TableSetupColumn("Power");
                ImGui::TableSetupColumn("Sight");
                ImGui::TableSetupColumn("Smell");
                ImGui::TableSetupColumn("Social");
                ImGui::TableSetupColumn("Altruism");
                ImGui::TableSetupColumn("Diet");
                ImGui::TableSetupColumn("Clan");
                ImGui::TableSetupColumn("Coords (X, Y)");
                
                // Замораживаем первую строку (шапку), чтобы она стояла на месте при прокрутке!
                ImGui::TableSetupScrollFreeze(0, 1);
                
                ImGui::TableHeadersRow();
                
                for (size_t i = 0; i < tracker_history.size(); ++i) {
                    const auto& info = tracker_history[i];
                    ImGui::TableNextRow();
                    
                    ImVec4 text_color = ImVec4(0.4f, 1.0f, 0.4f, 1.0f); // Зеленый для живых
                    if (!info.alive) {
                        if (info.death_reason == DeathReason::STARVATION) {
                            text_color = ImVec4(0.6f, 0.6f, 0.6f, 1.0f); // Серый для истощения
                        } else if (info.death_reason == DeathReason::COMBAT) {
                            text_color = ImVec4(1.0f, 0.4f, 0.4f, 1.0f); // Красный для убийства в бою
                        } else if (info.death_reason == DeathReason::OLD_AGE) {
                            text_color = ImVec4(0.55f, 0.27f, 0.07f, 1.0f); // Темно-коричневый для старости
                        } else {
                            text_color = ImVec4(0.6f, 0.6f, 0.6f, 1.0f);
                        }
                    }
                    
                    // Столбец 1: ID (Сделаем строку выделяемой по клику!)
                    ImGui::TableSetColumnIndex(0);
                    bool is_selected = (selected_dynasty_row_id == info.id);
                    char id_str[64];
                    sprintf(id_str, "%u##dyn_row_%zu", info.id, i);
                    if (ImGui::Selectable(id_str, is_selected, ImGuiSelectableFlags_SpanAllColumns)) {
                        selected_dynasty_row_id = info.id;
                    }
                    if (is_selected) {
                        ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, ImGui::GetColorU32(ImGuiCol_HeaderActive));
                    }
                    
                    // Столбец 2: Parent ID
                    ImGui::TableSetColumnIndex(1);
                    if (info.parent_id != 0) {
                        ImGui::TextColored(text_color, "%u", info.parent_id);
                    } else {
                        ImGui::TextColored(text_color, "Start Spwn");
                    }
                    
                    // Столбец 3: Тик рождения
                    ImGui::TableSetColumnIndex(2);
                    ImGui::TextColored(text_color, "%d", info.birth_tick);
                    
                    // Столбец 4: Возраст
                    ImGui::TableSetColumnIndex(3);
                    ImGui::TextColored(text_color, "%d / %d", info.age, info.max_age);
                    
                    // Столбец 5: Энергия (выводим её значение в любом состоянии!)
                    ImGui::TableSetColumnIndex(4);
                    ImGui::TextColored(text_color, "%.1f", info.energy);
                    
                    // Столбец 6: Размер (генетический/фактический)
                    ImGui::TableSetColumnIndex(5);
                    ImGui::TextColored(text_color, "%.2f / %.2f", info.genes.size, info.actual_size);
                    
                    // Столбец 7: Скорость
                    ImGui::TableSetColumnIndex(6);
                    ImGui::TextColored(text_color, "%.2f", info.genes.speed);
                    
                    // Столбец 8: Сила
                    ImGui::TableSetColumnIndex(7);
                    ImGui::TextColored(text_color, "%.2f", info.genes.power);
                    
                    // Столбец 9: Зрение
                    ImGui::TableSetColumnIndex(8);
                    ImGui::TextColored(text_color, "%.2f", info.genes.sight);
                    
                    // Столбец 10: Обоняние
                    ImGui::TableSetColumnIndex(9);
                    ImGui::TextColored(text_color, "%.2f", info.genes.smell);
                    
                    // Столбец 11: Социальность
                    ImGui::TableSetColumnIndex(10);
                    ImGui::TextColored(text_color, "%.2f", info.genes.socialBias);
                    
                    // Столбец 12: Альтруизм
                    ImGui::TableSetColumnIndex(11);
                    ImGui::TextColored(text_color, "%.2f", info.genes.altruism);
                    
                    // Столбец 13: Диета (с цветным кодированием!)
                    ImGui::TableSetColumnIndex(12);
                    ImVec4 diet_color = ImVec4(0.0f, 0.8f, 1.0f, 1.0f); // Голубой (травоядный)
                    const char* diet_label = "Herbivore";
                    if (info.genes.dietBias > 0.65f) {
                        diet_color = ImVec4(1.0f, 0.3f, 0.3f, 1.0f); // Красный (хищник)
                        diet_label = "Carnivore";
                    } else if (info.genes.dietBias >= 0.35f) {
                        diet_color = ImVec4(1.0f, 0.9f, 0.0f, 1.0f); // Жёлтый (всеядный)
                        diet_label = "Omnivore";
                    }
                    ImGui::TextColored(diet_color, "%.2f (%s)", info.genes.dietBias, diet_label);
                    
                    // Столбец 14: Клан (с цветом клана!)
                    ImGui::TableSetColumnIndex(13);
                    float h_hue = (info.species_signature / 32.0f) * 360.0f;
                    float r_cl, g_cl, b_cl;
                    ImGui::ColorConvertHSVtoRGB(h_hue / 360.0f, 0.8f, 0.9f, r_cl, g_cl, b_cl);
                    ImVec4 clan_color = ImVec4(r_cl, g_cl, b_cl, 1.0f);
                    ImGui::TextColored(clan_color, "Clan #%u", info.species_signature);
                    
                    // Столбец 15: Координаты
                    ImGui::TableSetColumnIndex(14);
                    if (info.last_x != -1) {
                        if (info.alive) {
                            ImGui::TextColored(text_color, "[%d, %d]", info.last_x, info.last_y);
                        } else {
                            const char* reason_str = "Dead";
                            if (info.death_reason == DeathReason::STARVATION) reason_str = "Exhaustion";
                            else if (info.death_reason == DeathReason::COMBAT) reason_str = "Killed";
                            else if (info.death_reason == DeathReason::OLD_AGE) reason_str = "Old Age";
                            ImGui::TextColored(text_color, "[%d, %d] (%s)", info.last_x, info.last_y, reason_str);
                        }
                    } else {
                        ImGui::TextColored(text_color, "N/A");
                    }
                }
                ImGui::EndTable();
            }
        }
        ImGui::End();
    }

    ImGui::Begin("Analytics");
    if (ImPlot::BeginPlot("Population Dynamics", ImVec2(-1, 300), ImPlotFlags_None)) {
        ImPlot::SetupAxes("Tick", "Population", ImPlotAxisFlags_AutoFit, ImPlotAxisFlags_AutoFit);
        if (historyTicks.size() > 0) {
            ImPlot::PlotLine("Herbivores", historyTicks.get_data(), historyHerbivores.get_data(), historyTicks.size(), 0, historyTicks.offset);
            ImPlot::PlotLine("Omnivores(0.35-0.65)", historyTicks.get_data(), historyOmnivores.get_data(), historyTicks.size(), 0, historyTicks.offset);
            ImPlot::PlotLine("Carnivores", historyTicks.get_data(), historyCarnivores.get_data(), historyTicks.size(), 0, historyTicks.offset);
            ImPlot::PlotLine("Plants", historyTicks.get_data(), historyPlants.get_data(), historyTicks.size(), 0, historyTicks.offset);
            ImPlot::PlotLine("Animals", historyTicks.get_data(), historyAnimals.get_data(), historyTicks.size(), 0, historyTicks.offset);
        }
        ImPlot::EndPlot();
    }
    ImGui::End();
}