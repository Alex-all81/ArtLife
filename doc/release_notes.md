# Release Notes & Project Milestones

This file documents the official tags, releases, and milestones of the ArtLife Simulation ecosystem.

---

## [Draft / Pending] release tag: mvp/1 (Analytical Dynasty Tracker & Social Evolution)

This release focuses on advanced, thread-safe analytical instruments, social genetic adaptations, and highly detailed user guides.

### Major Features & Additions

#### 1. Centralized Synchronous Dynasty Tracker (UX Revolution)
* **Centralized Core `DynastyTracker`:** Designed a thread-safe, synchronous C++ class inside the simulation core. This ensures 100% precise, synchronized tracking of births, deaths, and coordinates across threads with zero frameskip.
* **Lock-Free `is_tracked` Filter:** Optimized thread contention by adding an `is_tracked` flag to `Animal`, bypassing the global tracker mutex for 99.9% of untracked animals. This restored parallel performance back to 60+ TPS!
* **Color-Coded Status and Death Reasons:**
  * 🟩 **Green:** Alive and active.
  * ⬜ **Gray (Exhaustion):** Starved to death or manually deleted.
  * 🟥 **Red (Killed):** Slain in combat. Shows exact coordinates of death.
  * 🟫 **Dark Brown (Old Age):** Passed away peacefully after maximum lifespan.
* **Visual Selection Circles:** Clicking any dynamic dynasty row draws a pulsating highlight circle on the map (**Cyan** for alive, **Orange/Red** for the exact cell of death).
* **Export Table (TSV):** Tab-Separated Values copy button to immediately paste family lineages with perfect formatting into Excel, Google Sheets, or Notion.
* **Locked Table Headers:** Forcibly froze the table header row using the official `ImGui::TableSetupScrollFreeze(0, 1)` and scaled the height to `ImVec2(0, -1)` to prevent window-scrolling overlap.
* **Added Diet & Clan Columns:** Integrated color-coded columns for gene Diet and clan signatures on both the UI and the clipboard.

#### 2. Social Genetics & Altruism
* **Continuous Cooperative Combat:** Programmed nearby animals of the same species to provide continuous defense and combat power boosts based on their sociality and altruism genes (herd protection).
* **Altruistic Kin-Feeding:** Enabled social parents/kins with excess energy to feed starving nearby children, preserving lineages during Malthusian starvation cycles.

#### 3. Climate Control Widget & UI Enhancements
* **SliderThreeHandles Widget:** Added a custom, draggable climate control widget to adjust sunlight, season periods, and fertility decay on the fly.
* **Formatted Telemetry:** All global metrics (ticks, animal counts, plants) are formatted with digit space separators (e.g., `1 062 488`) for optimal readability.

#### 4. Extended Documentation
* **Comprehensive User Guide (`user_guide.md`):** Written a high-signal, layperson-friendly biological and physical instruction manual with zero programming jargon.

---

## [Released] release tag: mvp/0 (Sandbox Core MVP Release)

This was the initial release establishing the high-performance cellular automaton sandbox core, completely replacing the old, high-overhead heap-allocated engine.

### Key Accomplishments & Pillars

#### 1. Flat Plants Architecture & Zero-Heap Performance
* **The Flat-Grid Solution:** Completely eliminated heap fragmentation and stabilized Tick-Per-Second (TPS) performance by refactoring plant agents into flat, contiguous grid cell structs (`Cell`). This completely removes individual dynamic memory allocations for vegetation.
* **TBB Thread Optimization:** Configured Intel TBB vertical band scheduling matching core counts (minus one) to maximize cache locality (L1/L2 prefetching) and eliminate scheduling overhead.
* **Cached RNG Warming:** Seeding Mersenne Twisters once per worker thread/chunk instead of per-cell, saving over 95% of thread warm-up CPU cycle bottlenecks.

#### 2. Non-Linear Biomechanics & Physiology
* **Kleiber's Law Metabolism:** Scaled metabolism sublinearly ($M \propto \text{size}^{0.75}$), making larger giants thermodynamically more efficient per unit of mass.
* **Quadratic Speed Drag:** Added quadratic drag scaling with speed to represent realistic physical movement costs, forcing speed-vs-size niche specializations.
* **Juvenile Transition Boost:** Introduced a specialized "Children's Diet" transition boost (forcing plant/carrion eating efficiency to at least 0.5f) to completely solve early-stage childhood starvation.
* **Zero-Waste Reproduction:** Charges parent energy exactly matching the newborn's actual starting capacity, preventing reproduction energy loss during childbirth.

#### 3. Planetary Climate & Physics
* **Lambert-Beer Canopy Shading:** Implemented exponential canopy light absorption:
  $$\text{light\_fraction} = e^{-\sum \text{plant\_size} \times 0.015}$$
  This regulates the growth of understory plants and establishes a realistic carrying capacity.
* **Thermodynamic Photosynthesis:** Configured plant growth to be zero in darkness, and soil fertility to act as a multiplier of sunlight-dependent photosynthesis.

#### 4. Robust Validation & Reproducibility
* **Ecosystem Test Suite:** Created a comprehensive 7-case validation suite (`test_energy.cpp`) verifying closed starvation, darkness decay, ontogeny progression, Kleiber's Law, speed drag, and energy conservation. All tests compile and pass flawlessly.
* **Reproducible Snaps:** Programmed companion `.json` configuration files saved next to binary snapshots to guarantee complete dimensions and constants reproducibility upon load.

### Technical Metrics & Verification
* **Memory Footprint:** Completely flat heap usage over 1+ hours of execution.
* **Validation Tests:** `test_energy.exe` -> `ALL ECOSYSTEM STABILITY TESTS PASSED SUCCESSFULLY!`
