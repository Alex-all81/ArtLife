#include "Simulation.h"
#include <iostream>
#include <cassert>
#include <algorithm>

// Тест 1: Вымирание животных при полном исчезновении растений
void testAnimalStarvationOnPlantExtinction() {
    std::cout << "\n[Test 1] Running: Animal Starvation on Plant Extinction..." << std::endl;
    Simulation sim("config.json");
    
    sim.removePlants(100000); // Удаляем все растения
    
    float total_plant_energy = 0.0f;
    for (const auto& cell : sim.getGrid()) {
        total_plant_energy += cell.plant_energy;
    }
    assert(total_plant_energy == 0.0f);
    
    float prev_total_energy = 0.0f;
    int initial_animals = 0;
    for (const auto& cell : sim.getGrid()) {
        if (cell.animal.alive) {
            prev_total_energy += cell.animal.energy;
            initial_animals++;
        }
        prev_total_energy += cell.carrion;
    }
    
    std::cout << "Initial animal count: " << initial_animals << std::endl;
    std::cout << "Initial system energy: " << prev_total_energy << std::endl;
    
    bool extinct = false;
    for (int tick = 0; tick < 100; ++tick) {
        sim.update();
        
        float current_total_energy = 0.0f;
        int current_animals = 0;
        for (const auto& cell : sim.getGrid()) {
            if (cell.animal.alive) {
                current_total_energy += cell.animal.energy;
                current_animals++;
            }
            current_total_energy += cell.carrion;
        }
        
        // Энергия в закрытой системе без внешних вводов должна СТРОГО убывать
        if (current_total_energy > prev_total_energy) {
            std::cerr << "FAIL: Energy increased in closed system from " << prev_total_energy 
                      << " to " << current_total_energy << "!" << std::endl;
            assert(false);
        }
        
        prev_total_energy = current_total_energy;
        
        if (current_animals == 0) {
            std::cout << "Success: All animals went extinct in " << tick + 1 << " ticks!" << std::endl;
            extinct = true;
            break;
        }
    }
    
    assert(extinct);
    std::cout << "[Test 1] PASSED!" << std::endl;
}

// Тест 2: Вымирание растений в полной темноте (без животных)
void testPlantStarvationInDarkness() {
    std::cout << "\n[Test 2] Running: Plant Starvation in Darkness..." << std::endl;
    Simulation sim("config.json");
    
    sim.removeAnimals(100000); // Убираем всех животных
    sim.sunlight_base = 0.0f;  // Полная темнота!
    
    float prev_plant_energy = 0.0f;
    int initial_plant_cells = 0;
    for (const auto& cell : sim.getGrid()) {
        if (cell.plant_count > 0) {
            prev_plant_energy += cell.plant_energy;
            initial_plant_cells++;
        }
    }
    
    std::cout << "Initial plant occupied cells: " << initial_plant_cells << std::endl;
    std::cout << "Initial plant energy: " << prev_plant_energy << std::endl;
    
    bool extinct = false;
    for (int tick = 0; tick < 150; ++tick) {
        sim.update();
        
        float current_plant_energy = 0.0f;
        int current_plant_cells = 0;
        for (const auto& cell : sim.getGrid()) {
            if (cell.plant_count > 0) {
                current_plant_energy += cell.plant_energy;
                current_plant_cells++;
            }
        }
        
        // В темноте без фотосинтеза энергия растений должна строго убывать из-за метаболизма
        if (current_plant_energy > prev_plant_energy) {
            std::cerr << "FAIL: Plant energy increased in darkness from " << prev_plant_energy 
                      << " to " << current_plant_energy << "!" << std::endl;
            assert(false);
        }
        
        prev_plant_energy = current_plant_energy;
        
        if (current_plant_cells == 0) {
            std::cout << "Success: All plants went extinct in " << tick + 1 << " ticks!" << std::endl;
            extinct = true;
            break;
        }
    }
    
    assert(extinct);
    std::cout << "[Test 2] PASSED!" << std::endl;
}

// Тест 3: Полный коллапс общей экосистемы (растения + животные) в темноте
void testEcosystemCollapseInDarkness() {
    std::cout << "\n[Test 3] Running: Ecosystem Collapse in Darkness (Joint Co-existence)..." << std::endl;
    Simulation sim("config.json");
    
    sim.sunlight_base = 0.0f; // Полная темнота!
    
    float prev_total_energy = 0.0f;
    int initial_animals = 0;
    int initial_plant_cells = 0;
    for (const auto& cell : sim.getGrid()) {
        if (cell.animal.alive) {
            prev_total_energy += cell.animal.energy;
            initial_animals++;
        }
        if (cell.plant_count > 0) {
            prev_total_energy += cell.plant_energy;
            initial_plant_cells++;
        }
        prev_total_energy += cell.carrion;
    }
    
    std::cout << "Initial: Animals: " << initial_animals 
              << " | Plant Cells: " << initial_plant_cells << std::endl;
    std::cout << "Initial system-wide energy: " << prev_total_energy << std::endl;
    
    bool extinct = false;
    for (int tick = 0; tick < 200; ++tick) {
        sim.update();
        
        float current_total_energy = 0.0f;
        int current_animals = 0;
        int current_plant_cells = 0;
        for (const auto& cell : sim.getGrid()) {
            if (cell.animal.alive) {
                current_total_energy += cell.animal.energy;
                current_animals++;
            }
            if (cell.plant_count > 0) {
                current_total_energy += cell.plant_energy;
                current_plant_cells++;
            }
            current_total_energy += cell.carrion;
        }
        
        // В замкнутой мертвой системе без солнца энергия должна только убывать
        if (current_total_energy > prev_total_energy) {
            std::cerr << "FAIL: System energy increased in darkness from " << prev_total_energy 
                      << " to " << current_total_energy << "!" << std::endl;
            assert(false);
        }
        
        prev_total_energy = current_total_energy;
        
        if (current_animals == 0 && current_plant_cells == 0) {
            std::cout << "Success: Absolute ecosystem extinction (both plants and animals) in " 
                      << tick + 1 << " ticks!" << std::endl;
            extinct = true;
            break;
        }
    }
    
    assert(extinct);
    std::cout << "[Test 3] PASSED!" << std::endl;
}

int main() {
    try {
        testAnimalStarvationOnPlantExtinction();
        testPlantStarvationInDarkness();
        testEcosystemCollapseInDarkness();
        
        std::cout << "\n=============================================" << std::endl;
        std::cout << "ALL ECOSYSTEM STABILITY TESTS PASSED SUCCESSFULLY!" << std::endl;
        std::cout << "=============================================" << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Test failed with exception: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}
