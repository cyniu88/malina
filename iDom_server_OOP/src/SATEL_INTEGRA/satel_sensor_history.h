#pragma once

#include <chrono>
#include <ctime>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "json.hpp"

/**
 * Wpis historii wywołania czujnika ruchu.
 */
struct SatelSensorEvent
{
    int sensor_id = 0;
    std::string sensor_name;
    std::time_t timestamp = 0;

    nlohmann::json toJson() const;
    static SatelSensorEvent fromJson(const nlohmann::json &j);

    /**
     * Zwraca datę i godzinę w formacie "DD.MM.RRRR GG:MM:SS".
     */
    std::string getDateTimeString() const;
};

/**
 * Rejestruje wywołania czujników ruchu Satel i udostępnia historię.
 *
 * - Trwałość: zdarzenia są zapisywane do pliku JSON.
 * - Duplikaty: śledzi aktywne wejścia między cyklami checkSatel(); rejestruje
 *   tylko zbocze narastające (0→1).
 * - Bezpieczeństwo wątkowe: wewnętrzny mutex chroni m_events i m_activeSet.
 */
class SatelSensorHistory
{
public:
    static constexpr std::size_t DEFAULT_LIMIT = 20;

    explicit SatelSensorHistory(const std::string &persistPath);

    /**
     * Powiadamia o aktywnym zestawie wejść w bieżącym cyklu.
     * Rejestruje zdarzenie tylko dla wejść, które w poprzednim cyklu były nieaktywne.
     *
     * @param activeSensorIds  zbiór aktywnych ID w tym cyklu
     * @param sensorName       callable mapujące ID → nazwę
     */
    template <typename NameResolver>
    void processCycle(const std::set<int> &activeSensorIds, NameResolver &&sensorName);

    /**
     * Zwraca ostatnie `limit` zdarzeń, posortowane od najnowszego.
     */
    std::vector<SatelSensorEvent> getHistory(std::size_t limit = DEFAULT_LIMIT) const;

    /**
     * Zwraca liczbę zdarzeń pogrupowanych według nazwy pokoju.
     */
    std::map<std::string, std::size_t> getSensorCounts() const;

    /**
     * Zwraca sformatowany tekst historii (do zwrotu przez komendę).
     */
    std::string getHistoryText(std::size_t limit = DEFAULT_LIMIT) const;

    /**
     * Wczytuje historię z pliku (wywołaj raz przy starcie).
     */
    void load();

    /**
     * Zapisuje bieżącą historię do pliku.
     */
    void save() const;

    /**
     * Zwraca liczbę przechowywanych zdarzeń.
     */
    std::size_t size() const;

private:
    static constexpr std::size_t MAX_STORED_EVENTS = 1000;

    std::string m_persistPath;
    mutable std::mutex m_mutex;

    std::vector<SatelSensorEvent> m_events; ///< posortowane od najstarszego
    std::set<int> m_previouslyActive;       ///< wejścia aktywne w poprzednim cyklu

    void addEvent(const SatelSensorEvent &ev);
};

// ---------------------------------------------------------------------------
// Definicja szablonu musi być w nagłówku
// ---------------------------------------------------------------------------
template <typename NameResolver>
void SatelSensorHistory::processCycle(const std::set<int> &activeSensorIds,
                                      NameResolver &&sensorName)
{
    std::vector<int> newlyActive;
    for (int id : activeSensorIds)
    {
        if (!m_previouslyActive.contains(id))
            newlyActive.push_back(id);
    }

    m_previouslyActive = activeSensorIds;

    if (newlyActive.empty())
        return;

    nlohmann::json jsonToSave;
    {
        std::scoped_lock lk(m_mutex);
        const auto now = std::chrono::system_clock::to_time_t(
            std::chrono::system_clock::now());
        for (int id : newlyActive)
        {
            SatelSensorEvent ev;
            ev.sensor_id   = id;
            ev.sensor_name = sensorName(id);
            ev.timestamp   = now;
            addEvent(ev);
        }

        nlohmann::json arr = nlohmann::json::array();
        for (const auto &ev : m_events)
            arr.push_back(ev.toJson());
        jsonToSave["sensor_history"] = arr;
    }

    std::ofstream ofs(m_persistPath);
    if (!ofs.is_open())
    {
        std::cerr << "[SatelSensorHistory] processCycle() cannot open file: "
                  << m_persistPath << '\n';
        return;
    }
    ofs << std::setw(4) << jsonToSave << '\n';
}
