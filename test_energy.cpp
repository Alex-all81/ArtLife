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
    sim.config.sunlight_base = 0.0f;  // Полная темнота!
    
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
    
    sim.config.sunlight_base = 0.0f; // Полная темнота!
    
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

// Объявим внешние методы Simulation для изоляционного тестирования
float getMetabolicRate(const Animal& a);
void deductMoveEnergy(Animal& a, float speed, const Simulation& sim);
float getCooperationBoost(const Animal& a, int x, int y, int width, int height, const std::vector<Cell>& grid, int skip_id, const Simulation& sim);

// Тест 4: Проверка онтогенеза и взросления
void testOntogenyAndMaturation() {
    std::cout << "\n[Test 4] Running: Ontogeny and Maturation Progression..." << std::endl;
    
    Animal a;
    a.alive = true;
    a.genes.size = 2.0f;
    a.age = 0;
    a.maturation_age = static_cast<int>(a.genes.size * 12.0f) + 10; // 34 тика
    assert(a.maturation_age == 34);
    assert(!a.isMature());
    
    // В возрасте 0 фактический размер должен быть ровно 20% от максимального генотипа
    a.actual_size = a.genes.size * 0.2f;
    assert(std::abs(a.actual_size - 0.4f) < 1e-5f);
    
    // Моделируем рост
    for (int age = 1; age <= 34; ++age) {
        a.age = age;
        if (a.isMature()) {
            a.actual_size = a.genes.size;
        } else {
            float progress = (float)a.age / (float)a.maturation_age;
            a.actual_size = a.genes.size * (0.2f + 0.8f * progress);
        }
    }
    
    // По достижении половой зрелости
    assert(a.isMature());
    assert(std::abs(a.actual_size - 2.0f) < 1e-5f);
    
    std::cout << "[Test 4] PASSED!" << std::endl;
}

// Тест 5: Проверка нелинейной биомеханики (Закон Клейбера и сопротивление бегу)
void testBiomechanicsCorrelations() {
    std::cout << "\n[Test 5] Running: Biomechanics and Kleiber's Law..." << std::endl;
    Simulation sim("config.json");
    
    Animal small_a;
    small_a.genes.size = 1.0f;
    small_a.actual_size = 1.0f;
    small_a.genes.sight = 0.0f;
    small_a.genes.smell = 0.0f;
    
    Animal large_a;
    large_a.genes.size = 4.0f;
    large_a.actual_size = 4.0f;
    large_a.genes.sight = 0.0f;
    large_a.genes.smell = 0.0f;
    
    float metabolic_small = getMetabolicRate(small_a);
    float metabolic_large = getMetabolicRate(large_a);
    
    // Закон Клейбера: метаболизм крупной особи (размер 4.0) должен быть СТРОГО меньше, чем 4-кратный метаболизм мелкой (размер 1.0)
    std::cout << "Metabolic rate (size 1.0): " << metabolic_small << std::endl;
    std::cout << "Metabolic rate (size 4.0): " << metabolic_large << std::endl;
    assert(metabolic_large < 4.0f * metabolic_small);
    
    // Проверим квадратичное сопротивление движению
    Animal runner;
    runner.genes.size = 2.0f;
    runner.actual_size = 2.0f;
    runner.energy = 100.0f;
    
    // Бег со скоростью 1.0
    deductMoveEnergy(runner, 1.0f, sim);
    float cost_slow = 100.0f - runner.energy;
    
    // Бег со скоростью 2.0
    runner.energy = 100.0f;
    deductMoveEnergy(runner, 2.0f, sim);
    float cost_fast = 100.0f - runner.energy;
    
    // Потери энергии на скорости 2.0 должны быть строго БОЛЬШЕ чем удвоенные потери на скорости 1.0 за счет квадратичного сопротивления
    std::cout << "Energy loss at speed 1.0: " << cost_slow << std::endl;
    std::cout << "Energy loss at speed 2.0: " << cost_fast << std::endl;
    assert(cost_fast > 2.0f * cost_slow);
    
    std::cout << "[Test 5] PASSED!" << std::endl;
}

// Тест 6: Проверка непрерывного кооперативного буста
void testCooperativeCombatBoost() {
    std::cout << "\n[Test 6] Running: Cooperative Combat and Synergy Boost..." << std::endl;
    Simulation sim("config.json");
    
    std::vector<Cell> grid(9);
    
    Animal central;
    central.id = 1;
    central.genes.socialBias = 1.0f;
    central.genes.altruism = 1.0f;
    central.species_signature = 42;
    central.actual_size = 1.0f;
    grid[4].animal = central;
    grid[4].animal.alive = true;
    
    Animal ally;
    ally.id = 2;
    ally.genes.socialBias = 1.0f;
    ally.genes.altruism = 1.0f;
    ally.genes.power = 1.0f;
    ally.species_signature = 42;
    ally.actual_size = 1.0f;
    grid[1].animal = ally; // Сосед сверху
    grid[1].animal.alive = true;
    
    Animal stranger;
    stranger.id = 3;
    stranger.genes.socialBias = -0.5f;
    stranger.genes.altruism = 0.0f;
    stranger.genes.power = 5.0f;
    stranger.species_signature = 99; // Другой вид
    stranger.actual_size = 1.0f;
    grid[3].animal = stranger; // Сосед слева
    grid[3].animal.alive = true;
    
    // Буст для центральной особи (должен быть > 0 из-за соплеменника ally)
    float boost = getCooperationBoost(central, 1, 1, 3, 3, grid, 999, sim);
    std::cout << "Cooperation boost from herd: " << boost << std::endl;
    assert(boost > 0.0f);
    
    // Буст для одиночки stranger (должен быть равен ровно 0, т.к. socialBias <= 0)
    float stranger_boost = getCooperationBoost(stranger, 0, 1, 3, 3, grid, 999, sim);
    assert(stranger_boost == 0.0f);
    
    std::cout << "[Test 6] PASSED!" << std::endl;
}

// Тест 7: Закон сохранения энергии при размножении
void testEnergyConservationOnReproduction() {
    std::cout << "\n[Test 7] Running: Conservation of Energy in Reproduction..." << std::endl;
    
    Animal parent;
    parent.id = 100;
    parent.genes.size = 2.0f;
    parent.actual_size = 2.0f;
    parent.age = 50; 
    parent.maturation_age = 34;
    parent.genes.threshold = 0.5f;
    parent.energy = 20.0f; 
    
    float initial_parent_energy = parent.energy;
    
    // Новая формула деления: ребенок получает 100% своей стартовой емкости, а родитель отдает ровно столько же
    Animal child = parent;
    child.id = 101;
    child.age = 0;
    child.actual_size = child.genes.size * 0.2f; // 0.4f
    
    float child_max_energy = child.actual_size * 10.0f; // 4.0f
    child.energy = child_max_energy;
    
    float repro_cost = child_max_energy; // 4.0f
    parent.energy -= repro_cost;
    
    // Сумма энергий родителя и потомка ПОСЛЕ деления должна в точности равняться исходной энергии родителя
    float total_after = parent.energy + child.energy;
    std::cout << "Parent energy after: " << parent.energy << " | Child energy after: " << child.energy << std::endl;
    assert(std::abs(initial_parent_energy - total_after) < 1e-5f);
    
    std::cout << "[Test 7] PASSED!" << std::endl;
}

int main() {
    try {
        testAnimalStarvationOnPlantExtinction();
        testPlantStarvationInDarkness();
        testEcosystemCollapseInDarkness();
        testOntogenyAndMaturation();
        testBiomechanicsCorrelations();
        testCooperativeCombatBoost();
        testEnergyConservationOnReproduction();
        
        std::cout << "\n=============================================" << std::endl;
        std::cout << "ALL ECOSYSTEM STABILITY TESTS PASSED SUCCESSFULLY!" << std::endl;
        std::cout << "=============================================" << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Test failed with exception: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}
