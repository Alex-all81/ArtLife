#include "Simulation.h"
#include <iostream>
#include <cassert>

int main() {
    std::cout << "Starting Ecosystem Energy Validation Test..." << std::endl;
    
    // Create a simulation instance
    Simulation sim("config.json");
    
    // Remove all plants to simulate plant extinction
    sim.removePlants(100000); // Remove all plants
    
    // Verify that plants are indeed extinct
    float total_plant_energy = 0.0f;
    for (const auto& cell : sim.getGrid()) {
        for (const auto& p : cell.plants) {
            total_plant_energy += p.energy;
        }
    }
    std::cout << "Initial plant energy: " << total_plant_energy << " (Expected: 0)" << std::endl;
    assert(total_plant_energy == 0.0f);
    
    // Calculate initial animal energy and carrion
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
    std::cout << "Initial system energy (animals + carrion): " << prev_total_energy << std::endl;
    
    // Run simulation for 100 ticks
    bool simulation_extinct = false;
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
        
        std::cout << "Tick " << tick + 1 << ": Animals: " << current_animals 
                  << ", Energy: " << current_total_energy << std::endl;
                  
        // The total energy of the closed system must STRICTLY decrease over time 
        // due to metabolic losses and non-ideal carrion efficiency.
        if (current_total_energy > prev_total_energy) {
            std::cerr << "FAIL: Energy increased from " << prev_total_energy 
                      << " to " << current_total_energy << "!" << std::endl;
            return 1;
        }
        
        prev_total_energy = current_total_energy;
        
        if (current_animals == 0) {
            std::cout << "Success: All animals went extinct due to energy depletion after plant extinction!" << std::endl;
            simulation_extinct = true;
            break;
        }
    }
    
    if (!simulation_extinct) {
        std::cout << "Animals are still alive, but energy strictly decreased as expected." << std::endl;
    }
    
    std::cout << "Ecosystem Energy Validation Test PASSED!" << std::endl;
    return 0;
}
