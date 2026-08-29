# ArtLife Sim: User Guide & Simulation Mechanics

Welcome to **ArtLife Sim v2.0**, an advanced evolutionary sandbox where plants and animals interact, reproduce, and adapt under biophysical, environmental, and social constraints. 

This guide is designed for educators, biologists, and simulation enthusiasts. It explains the core rules of life in this virtual world, the genetic makeup of its inhabitants, and how to use the interactive control panels to observe, save, and guide the ecosystem.

---

## 1. Core Ecosystem Rules & Biology

The world of ArtLife is a cellular grid where every square represents a small micro-biome. Nutrition flows continuously from the sun and soil into plants, then into animals, and finally back into the soil, forming a closed, biologically accurate loop.

### A. Plant Growth & Canopy Physics
* **Vegetation Density:** Each grid cell can support a dense community of plants (tracked as a density value from 0 to 255). 
* **The Canopy Shade Law (Lambert-Beer Shading):** Plants naturally grow in overlapping layers. Taller plants block sunlight from reaching the ground, modeled exponentially:
  $$\text{light\_fraction} = e^{-\sum \text{plant\_size} \times 0.015}$$
  This shading effect naturally limits maximum vegetation density, establishing a realistic local carrying capacity.
* **Sunlight & Fertility:** Photosynthesis requires both light and soil nutrients.
  * In darkness (such as night cycles or seasonal changes), plant growth stops entirely.
  * Soil fertility acts as a direct multiplier of sunlight-driven growth.

### B. The Excrement & Nutrient Cycle (Круговорот веществ и Удобрение)
Nutrition in the soil is depleted by growing plants and must be continuously replenished:
* **Organic Manure (Экскременты):** Digestion is not 100% efficient. When herbivores graze on plants, and when carnivores digest meat or scavenge carrion, a percentage of the consumed organic energy is discarded as **manure/feces** onto their current cell. This manure instantly fertilizes the soil, raising its **fertility** value.
* **Decomposition (Разложение трупов):** When an animal dies, its physical mass remains on the ground as **carrion** (biomass). Scavengers can eat this carrion. Any uneaten carrion slowly decomposes over time, returning rich organic nutrients to the soil and permanently restoring local fertility.

### C. Animal Genotypes & Genetics
Every animal is born with a unique set of **11 hereditary genes** that dictate its physical properties, sensory ranges, and behavioral instincts:
1. **Size (Размер):** Determines the adult body mass and physical volume.
2. **Speed (Скорость):** Governs movement rate. Faster animals expend significantly more energy.
3. **Power (Сила):** Dictates physical combat effectiveness.
4. **Sight (Зрение):** Sets the visual range to locate plants, carrion, mates, or threats.
5. **Smell (Обоняние):** Sets the olfactory range to sense food or other animals beyond visual range.
6. **Social Bias (Стадность):** Drives the instinct to seek out and gather near members of the same species.
7. **Altruism (Альтруизм):** Dictates the willingness to cooperate, defend, or share food with relatives.
8. **Diet Bias (Диета):** Determines the animal's place on the food web (see below).
9. **Reproduction Threshold (Порог размножения):** The energy reserve percentage required before the animal can split and reproduce.
10. **Mutability (Мутагенность):** Controls how volatile the genes are during reproduction.
11. **Impulsivity (Импульсивность):** Governs the frequency of random exploratory movements versus targeted search behaviors.

### D. The Food Web & Eating Mechanics
* **Diet Spectrum:** Diet is not a simple label but a continuous genetic spectrum from `0.0` to `1.0`:
  * **Herbivores (`DietBias` < 0.35):** Feed strictly on plants. Their stomachs are highly optimized to digest vegetation, but they cannot digest meat or carrion.
  * **Omnivores (`DietBias` between 0.35 and 0.65):** Opportunistic feeders. They can eat both plants and meat, though with average efficiency.
  * **Carnivores (`DietBias` > 0.65):** True predators and scavengers. They cannot eat plants. They must actively hunt living prey or seek out decaying carrion.
* **Childhood Diet Boost:** Newborns are born fragile and small (at 20% of their adult genetic size). To protect juveniles from their high relative metabolism, they receive a transition dietary boost (a minimum digestion efficiency of 0.5) allowing them to eat both plants and meat until they mature.
* **Non-Wasting Reproduction:** Parents transfer a portion of their energy to their offspring during birth. The energy cost of childbirth is exactly equal to the newborn's starting capacity, preventing any systemic energy waste.

### E. Movement, Energy & Kleiber's Law
* **Metabolic Scaling (Kleiber's Law):** Animal energy consumption scales sublinearly with body mass ($M \propto \text{size}^{0.75}$). This means a single large animal is thermodynamically more efficient and consumes less food per pound than ten tiny ones, creating a natural evolutionary advantage for larger body sizes.
* **Quadratic Speed Cost:** Moving fast is incredibly exhausting. The energy cost of locomotion scales quadratically with speed ($\text{cost} \propto \text{speed}^2$). This prevents animals from evolving infinite speeds without starving.
* **Cooperative Combat (Herd Protection):** Nearby animals of the same clan provide a continuous defense boost based on their Sociality and Altruism genes. A tight-knit herd of small herbivores can cooperatively fight off a large, solitary predator.
* **Kin Energy Sharing:** Altruistic animals with an energy surplus will automatically share food and feed starving children or relatives nearby, stabilizing the lineage against starvation.

---

## 2. Interactive User Interface (GUI)

The simulator is designed to be highly responsive, dividing the screen into several functional panels:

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

### A. Main World View Map & Legend Isolation (Выделение в легенде)
The central viewport displays the grid. You can toggle between several high-contrast view modes:
1. **Classic Mode:** A combined view of the complete ecosystem. 
   * **Animals (Blue to Red):** Blue pixels are Herbivores, Yellow are Omnivores, and Red are Carnivores.
   * **Plants (Green intensity):** Brightness indicates plant density (scaled using a non-linear power-law curve to maximize visual contrast).
   * **Soil Fertility (Grayscale background):** Black is barren, white is highly fertile.
2. **Animals Only:** Displays only animal locations and dietary classes, hiding plants.
3. **Plants & Density:** Visualizes vegetation density gradients.
4. **Genetic Heatmaps:** Color-code animals across the map based on specific genes (Energy, Age, Diet, Size, Speed, Power, Social, Altruism) to observe evolutionary trends.
* **Legend Range Isolation (Выделение кликом):** When viewing any Heatmap, you can left-click and hold directly on the gradient legend at the top. This dims all unrelated cells, **highlighting only animals or cells within the chosen range (+/- 10% deviation)**. The tooltip immediately shows what percentage of the entire landscape or animal population falls within your selection!

### B. Climate Control Panel
Adjust global world parameters on the fly using the custom slider handles:
* **Sunlight Base:** Sets the baseline solar radiation.
* **Seasons Period:** Sets the speed of seasonal temperature and light oscillations.
* **Fertility Decay:** Adjusts how quickly soil nutrients deplete under heavy vegetation.

### C. Selected Cell Info Panel (Наблюдение за ячейкой)
Left-clicking on any grid square opens the **Selected Cell Info** panel. It displays a wealth of real-time diagnostic parameters:
* **Soil/Vegetation Data:** Soil Fertility, Carrion density, Plant count (0–255), total Plant Energy, and average Plant Genes (Size & Toughness/Power).
* **Animal Diagnostics (if present):** Displays the animal's ID, Parent ID, current age, maximum age, energy, genetic size, actual size, speed, power, sensory sight, sensory smell, sociality, and altruism.
* **Hereditary Radar Octagram (Радарный график генов):** A beautiful 8-axis spider chart visually depicting the animal's physical and behavioral "ecological profile". You can instantly see if the animal is a heavy slow tank, a social herder, or a fast solitary hunter.
* **"Track Animal & Offspring" Button:** Click this to register this animal as the patriarch of a tracked dynasty.

### D. Mutation & Genetic Controls (Управление мутациями)
Inside the **Intervention Panel**, you can adjust sliders governing the mutation engine during reproduction:
* **Mutation Step (Шаг мутации):** Controls the maximum variance of genes when copied to children (larger step means faster, more volatile adaptations; smaller step means stabler traits).
* **Replace Factor (Шанс замены):** Dictates the probability that a gene is completely randomized rather than slightly mutated during birth, opening up the gene pool to sudden, drastic leaps.

### E. Global Genes Analysis Window (Окно глобального анализа)
The **Genes** (or **Analytics**) window draws real-time historical graphs:
* **Population Dynamics:** Track the counts of Herbivores, Omnivores, Carnivores, and Plants over thousands of ticks.
* **Genetic Drift Plots:** View the global average distribution of active genes across the entire world, helping you identify if the world is currently selecting for giants, fast runners, or high altruism.

### F. Save/Load & JSON Configuration (Сохранения и Конфигурация)
* **Starting Configuration (`config.json`):** Holds all default physical, metabolic, and social constants. You can edit this file to change the world size, initial populations, or biological costs before starting the application.
* **Binary Snapshots (`.bin` files):** You can save the entire state of the grid, plant densities, and animal properties into a binary file.
* **Reproducibility JSONs (`.bin.json`):** Saving a snapshot automatically creates a companion `.json` configuration next to it. This companion config saves all exact constants and dimensions of the world, guaranteeing 100% flawless reproducibility when loading a snapshot.

### G. Analytical Dynasty Tracker Table
Track family lines across multiple generations in a thread-safe, synchronous tabular view:
* **Color-Coded Status & Death Reasons:**
  * 🟩 **Green:** The animal is alive and moving.
  * ⬜ **Gray (Exhaustion):** Perished due to starvation, metabolic exhaustion, or manual deletion.
  * 🟥 **Red (Killed):** Slain in combat by a predator. Displays the exact coordinates and energy at death.
  * 🟫 **Dark Brown (Old Age):** Passed away peacefully of old age after exceeding its maximum lifespan.
* **Interactive Highlights:** Selecting any row in the table draws a pulsating circular highlight on the map (**Cyan** for living, **Orange/Red** for the exact cell of perishing) so you can inspect where they lived or died.
* **Spreadsheet Export:** Clicking **"Copy Table (TSV)"** formats the entire dynamic lineage history as a Tab-Separated Values string in your clipboard. You can immediately paste it into **Excel, Google Sheets, or Notion** for scientific charting!

---

## 3. Recommended Workflows

### Observing the "Red Queen" Evolutionary Arms Race
1. Adjust **Sunlight Base** to a moderate level and let plants populate the world.
2. Spawn a balanced starting population of Herbivores and Carnivores.
3. Observe how herbivores cluster into social herds for protection (using cooperative defense genes), while predators develop extreme speed or power to breach herd defenses.
4. Watch how a successful predatory lineage overpopulates, consumes all prey, and collapses due to starvation, allowing plants and prey to recover.

### Quantitative Genetic Analysis in Excel
1. Select an active patriarch on the map and click **"Track Animal & Offspring"**.
2. Let the simulation run for 500 ticks to populate several generations in the Dynasty Tracker.
3. Click **"Copy Table (TSV)"**, open Excel, and paste the table.
4. Plot average size vs. age at death, and discover how natural selection favors specific combinations of speed and size over generations!
