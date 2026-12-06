#pragma once

#include <string>
#include <vector>
#include <set>
#include <mutex>
#include <ctime>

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
 * - Trwałość: zdarzenia są zapisywane do pliku JSON przez iDom_SAVE_STATE.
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
     * @param sensorName       funkcja mapująca ID → nazwę (może zwrócić pusty string
     *                         gdy ID jest nieznane)
     */
    void processCycle(const std::set<int> &activeSensorIds,
                      const std::function<std::string(int)> &sensorName);

    /**
     * Zwraca ostatnie `limit` zdarzeń, posortowane od najnowszego.
     */
    std::vector<SatelSensorEvent> getHistory(std::size_t limit = DEFAULT_LIMIT) const;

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
