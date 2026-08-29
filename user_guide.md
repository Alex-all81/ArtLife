# ArtLife Sim: User Guide & Simulation Mechanics

Welcome to **ArtLife Sim v2.0**, an advanced, highly concurrent multi-agent evolutionary sandbox where plants and animals evolve under thermodynamic, physical, and social constraints.

This guide explains the simulation's rules, user interface elements, and how to use the interactive analytic modules to observe and intervene in the ecosystem.

---

## 1. Simulation Core & Physics Rules

The simulation operates as a highly optimized cellular automaton using thread-safe worker pools and a flat grid architecture. It is built upon real-world biophysical, biological, and metabolic laws.

### A. Plant Dynamics & Canopy Physics
* **Flat Aggregated Grid:** Plants do not have individual heap allocations. Instead, each grid cell tracks plant density (`plant_count`, 0–255), total biomass energy (`plant_energy`), and plant genetics (`plant_genes`).
* **Canopy Light Shadowing (Lambert-Beer Law):** Plants grow in layers. The top layers shade the bottom layers, modeled exponentially:
  $$\text{light\_fraction} = e^{-\sum \text{plant\_size} \times 0.015}$$
  This prevents infinite plant growth and naturally establishes a carrying capacity per cell.
* **Sunlight and Fertility dependency:** Plant photosynthesis requires both sunlight and soil fertility.
  * In darkness (seasons or shadows), plant growth is strictly **zero**.
  * Soil fertility acts as a multiplier of sunlight-dependent photosynthesis, not an addition.
  * When plants are eaten, decayed bodies return nutrients to the soil, slowly restoring fertility.

### B. Animal Physiology & Ontogeny
* **Kleiber's Law (Metabolic Scaling):** Animal base metabolism scales sublinearly with its physical size ($M \propto \text{size}^{0.75}$), making larger animals thermodynamically more efficient per unit of mass:
  $$\text{metabolism} = 0.15 \times \text{actual\_size}^{0.75} + \text{sensory\_cost} + 0.3$$
* **Quadratic Speed Drag:** Moving requires energy. The physical drag scales quadratically with speed, forcing animals to evolve realistic size-vs-speed trade-offs:
  $$\text{movement\_energy\_cost} = 0.5 \times \text{speed}^2 \times \text{actual\_size}$$
* **Ontogeny & Maturation:**
  * Children are born at **20%** of their genetic size (`genes.size`).
  * They grow and mature gradually over time.
  * **Children's Diet (Transition Boost):** To solve the biological bottleneck of high childhood metabolism, juveniles receive a minimum efficiency boost of **0.5** for eating both plants and meat, preventing early-stage starvation.
* **Non-Wasting Reproduction:** During reproduction, the parent is charged energy exactly matching the newborn's actual physical starting capacity, completely eliminating energy waste during childbirth.

### C. Social Genetics & Altruism
* **Continuous Cooperative Combat (Herd Protection):** Animals nearby of the same species provide a continuous defense and combat boost based on their sociality and altruism genes. This allows herd defense against large predators:
  $$\text{cooperation\_boost} = \sum_{\text{neighbors}} \text{socialBias} \times \text{altruism}$$
* **Altruistic Kin-Feeding:** Starving children can be fed directly by altruistic parents/kins nearby who share their energy surplus. This stabilizes populations during Malthusian starvation cycles and preserves genetic lineages.

---

## 2. Interactive Graphical Interface (GUI)

The GUI is developed in Dear ImGui and operates asynchronously from the simulation thread, ensuring maximum frame rate performance even when the simulation is under heavy load.

```
+-------------------------------------------------------------------+
|  [ File ] [ Options ]                                             |
+------------------------------------+------------------------------+
|                                    |  [ CLIMATE CONTROL ]         |
|                                    |  Sunlight Base: [==========] |
|                                    |  Seasons period: [=======]   |
|            WORLD VIEW              |                              |
|               MAP                  +------------------------------+
|                                    |  [ INTERVENTION PANEL ]      |
|                                    |  [ Step ] [ Pause ]          |
|                                    |  [ Clear Animals / Plants ]  |
|                                    +------------------------------+
|                                    |  [ SELECTED CELL INFO ]      |
|                                    |  Animal ID: 106877254        |
|                                    |  [ Track Animal & Offspring ]|
+------------------------------------+------------------------------+
|  [ ANIMAL DYNASTY TRACKER ]                                       |
|  ID | Parent ID | Born | Age | Energy | Diet | Clan | Coords      |
|  [ Copy Table (TSV) ]                                             |
+-------------------------------------------------------------------+
```

### A. World View Map & Modes
The central panel displays the cellular grid. You can switch between several high-contrast view modes:
1. **Classic (Both):** Represents the complete ecosystem. 
   * **Blue to Red pixels:** Animals (Blue: Herbivore, Yellow: Omnivore, Red: Carnivore).
   * **Green intensity:** Plants (scaled non-linearly using a power-law with $\gamma = 0.4$ for 0–255 plant density contrast).
   * **Grayscale background:** Soil fertility (black is barren, white is fertile).
2. **Animals Only:** Hides vegetation, displaying only animal positions and dietary classes.
3. **Plants & Density:** Displays vegetation density gradients.
4. **Heatmap modes:** Visualize genetic distributions across the world (Energy, Age, Diet, Size, Speed, Power, Social, Altruism).

### B. Climate Control Panel
Features a draggable, custom **SliderThreeHandles** widget allowing real-time adjustment of planetary parameters:
* **Sunlight Base:** Adjusts global solar radiation.
* **Seasons Period:** Sets the duration of planetary seasonal cycles.
* **Fertility Decay:** Adjusts the rate at which soil nutrients are depleted by vegetation.

### C. Analytical Dynasty Tracker Table
When you select an animal on the map and click **"Track Animal & Offspring"**, a dedicated analytical table opens:
* **Synchronous Thread-Safe Core:** Driven by the lock-free, high-performance `DynastyTracker` module in the core, ensuring 0% frameskip and 100% correct, synchronized genealogical trees.
* **Color-Coded Status and Death Causes:**
  * 🟩 **Green (Alive):** The animal is alive and moving.
  * ⬜ **Gray (Exhaustion):** Starved to death or manually removed by the user.
  * 🟥 **Red (Killed):** Slain in combat by a predator. Displays the exact location and energy of death.
  * 🟫 **Dark Brown (Old Age):** Passed away peacefully after exceeding its maximum lifespan (`max_age`).
* **Interactive Highlights:** Clicking on any row in the table (alive or dead) instantly highlights the individual on the map with a pulsating circle (**Cyan** for living, **Orange/Red** for the exact cell of death).
* **Exporting to Excel:** Features a **"Copy Table (TSV)"** button. One click copies the entire dynamic dynasty history into your clipboard in Tab-Separated Values format, ready to be pasted directly into Excel, Google Sheets, or Notion.

### D. Simulation Controls & Intervention
* **Continuous Step Button:** Holding down the **"Step"** button advances the simulation step-by-step at exactly 60 TPS.
* **Pause-Plotting:** History charts continue to record and draw telemetry data even when stepping while paused.
* **Clear Buttons:** Instant **"Clear Animals"** and **"Clear Plants"** buttons inside the Intervention panel to wiped out populations and test recolonization.
* **Formatted Telemetry:** All global metrics (ticks, animal counts, plants) are formatted with digit space separators (e.g., `1 062 488`) for optimal readability.

---

## 3. How to Use the Sandbox (Common Workflows)

### Tracking a Family Lineage
1. Select an interesting animal on the map (e.g., a fast red predator on a classic view).
2. In the **Selected Cell Info** window, look at its genetic octagram/stats, and click **"Track Animal & Offspring"**.
3. The **Dynasty Tracker** window will open. You can unpause the simulation.
4. Watch as the children, grandchildren, and subsequent generations are born, spread across the map, establish herds, defend themselves, and die.
5. Click **"Copy Table (TSV)"**, open Excel, press `Ctrl+V`, and immediately begin analyzing genetic drift, average age at death, and family survival rates!

### Testing Recolonization and Carrying Capacity
1. Click **"Clear Animals"** to clear the grid.
2. Adjust the **Sunlight Base** slider to high, let plants populate the entire grid.
3. Use the **Intervention Panel** to spawn 500 new animals.
4. Watch how the population reaches local carrying capacity, regulated by the Lambert-Beer canopy law.
