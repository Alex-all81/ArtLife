#include "Simulation.h"
#include "GUI.h"
#include <iostream>
#include <chrono>
#include <ctime>
#include <sstream>
#include <iomanip>

namespace {

// Формирует имя файла конфигурации текущего экземпляра программы, например
// "config_20260907_143012.json". Каждый запуск работает со своей собственной
// копией, не трогая общий config.json, пока пользователь явно не нажмёт
// "Save as Default" в World Configuration Panel.
std::string makeInstanceConfigPath() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    std::ostringstream oss;
    oss << "config_" << std::put_time(&tm, "%Y%m%d_%H%M%S") << ".json";
    return oss.str();
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        // Загружаем общий дефолтный конфиг (если его нет/он битый - останутся
        // значения по умолчанию из WorldConfig) и материализуем персональную
        // копию для этого экземпляра через saveToFile - так гарантированно
        // получаем валидный JSON независимо от состояния исходного файла.
        WorldConfig defaults;
        defaults.loadFromFile("config.json");

        std::string instanceConfigPath = makeInstanceConfigPath();
        defaults.saveToFile(instanceConfigPath);

        Simulation sim(instanceConfigPath);
        GUI gui(sim);
        gui.run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal Error: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}
