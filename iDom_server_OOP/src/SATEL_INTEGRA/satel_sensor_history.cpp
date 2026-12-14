#include "satel_sensor_history.h"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

// ---------------------------------------------------------------------------
// SatelSensorEvent
// ---------------------------------------------------------------------------

nlohmann::json SatelSensorEvent::toJson() const
{
    nlohmann::json j;
    j["sensor_id"]   = sensor_id;
    j["sensor_name"] = sensor_name;
    j["timestamp"]   = static_cast<std::int64_t>(timestamp);
    return j;
}

SatelSensorEvent SatelSensorEvent::fromJson(const nlohmann::json &j)
{
    SatelSensorEvent ev;
    ev.sensor_id   = j.at("sensor_id").get<int>();
    ev.sensor_name = j.at("sensor_name").get<std::string>();
    ev.timestamp   = static_cast<std::time_t>(j.at("timestamp").get<std::int64_t>());
    return ev;
}

std::string SatelSensorEvent::getDateTimeString() const
{
    std::tm tm_buf{};
#ifdef _WIN32
    localtime_s(&tm_buf, &timestamp);
#else
    localtime_r(&timestamp, &tm_buf);
#endif
    std::ostringstream oss;
    oss << std::setfill('0')
        << std::setw(2) << tm_buf.tm_mday        << '.'
        << std::setw(2) << (tm_buf.tm_mon + 1)   << '.'
        << std::setw(4) << (tm_buf.tm_year + 1900) << ' '
        << std::setw(2) << tm_buf.tm_hour         << ':'
        << std::setw(2) << tm_buf.tm_min          << ':'
        << std::setw(2) << tm_buf.tm_sec;
    return oss.str();
}

// ---------------------------------------------------------------------------
// SatelSensorHistory
// ---------------------------------------------------------------------------

SatelSensorHistory::SatelSensorHistory(const std::string &persistPath)
    : m_persistPath(persistPath)
{
}

void SatelSensorHistory::load()
{
    std::scoped_lock lk(m_mutex);
    std::ifstream ifs(m_persistPath);
    if (!ifs.is_open())
        return;

    try
    {
        nlohmann::json j;
        ifs >> j;
        if (j.contains("sensor_history") && j["sensor_history"].is_array())
        {
            for (const auto &item : j["sensor_history"])
                m_events.push_back(SatelSensorEvent::fromJson(item));
        }
    }
    catch (const nlohmann::json::exception &e)
    {
        std::cerr << "[SatelSensorHistory] load() JSON error: " << e.what() << '\n';
        m_events.clear();
    }
}

void SatelSensorHistory::save() const
{
    nlohmann::json jsonToSave;
    {
        std::scoped_lock lk(m_mutex);
        nlohmann::json arr = nlohmann::json::array();
        for (const auto &ev : m_events)
            arr.push_back(ev.toJson());
        jsonToSave["sensor_history"] = arr;
    }

    std::ofstream ofs(m_persistPath);
    if (!ofs.is_open())
    {
        std::cerr << "[SatelSensorHistory] save() cannot open file: "
                  << m_persistPath << '\n';
        return;
    }
    ofs << std::setw(4) << jsonToSave << '\n';
}

std::vector<SatelSensorEvent> SatelSensorHistory::getHistory(std::size_t limit) const
{
    std::scoped_lock lk(m_mutex);
    std::vector<SatelSensorEvent> result;

    auto count = std::min(limit, m_events.size());
    result.reserve(count);
    for (auto it = m_events.rbegin();
         it != m_events.rend() && result.size() < count; ++it)
        result.push_back(*it);
    return result;
}

std::map<std::string, std::size_t> SatelSensorHistory::getSensorCounts() const
{
    std::scoped_lock lk(m_mutex);
    std::map<std::string, std::size_t> counts;
    for (const auto &event : m_events)
        ++counts[event.sensor_name];
    return counts;
}

std::string SatelSensorHistory::getHistoryText(std::size_t limit) const
{
    auto events = getHistory(limit);
    if (events.empty())
        return "Brak zarejestrowanych wywołań czujników ruchu.";

    std::ostringstream oss;
    oss << "Historia wywołań czujników ruchu:\n\n";
    for (const auto &ev : events)
    {
        oss << ev.getDateTimeString()
            << " - " << ev.sensor_name
            << " (ID: " << ev.sensor_id << ")\n";
    }
    return oss.str();
}

std::size_t SatelSensorHistory::size() const
{
    std::scoped_lock lk(m_mutex);
    return m_events.size();
}

void SatelSensorHistory::addEvent(const SatelSensorEvent &ev)
{
    m_events.push_back(ev);
    if (m_events.size() > MAX_STORED_EVENTS)
        m_events.erase(m_events.begin(),
                       m_events.begin() +
                           static_cast<std::ptrdiff_t>(m_events.size() - MAX_STORED_EVENTS));
}
