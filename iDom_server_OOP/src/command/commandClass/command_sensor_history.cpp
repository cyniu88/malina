#include "command_sensor_history.h"

#include <sstream>

#include "json.hpp"
#include "../../iDom_server_OOP.h"
#include "../../HOUSE/house_room_handler.h"
#include "../../SATEL_INTEGRA/satel_sensor_history.h"

command_sensor_history::command_sensor_history(const std::string &name) : command(name)
{
}

std::string command_sensor_history::execute(std::vector<std::string> &v, thread_context *context)
{
    if (!context || !context->main_house_room_handler)
        return "Brak dostępu do historii czujników.";

    if (!context->main_house_room_handler->m_satelSensorHistory)
        return "Historia czujników nie jest zainicjalizowana.";

    std::size_t parameterIndex = 1;
    if (!v.empty() && v[0] == "sensor")
    {
        if (v.size() < 2)
            return "Nieprawidłowa komenda. Użyj: sensor history [liczba] lub sensor all.";

        if (v[1] == "all")
        {
            if (v.size() != 2)
                return "Komenda sensor all nie przyjmuje parametrów.";

            nlohmann::json result = nlohmann::json::object();
            for (const auto &[roomName, count] :
                 context->main_house_room_handler->m_satelSensorHistory->getSensorCounts())
                result[roomName] = count;
            return result.dump(4);
        }

        if (v[1] != "history")
            return "Nieprawidłowa komenda. Użyj: sensor history [liczba] lub sensor all.";
        parameterIndex = 2;
    }

    std::size_t limit = SatelSensorHistory::DEFAULT_LIMIT;

    if (v.size() > parameterIndex)
    {
        try
        {
            int parsed = std::stoi(v[parameterIndex]);
            if (parsed < 1)
                return "Podana liczba wpisów musi być większa od zera.";
            limit = static_cast<std::size_t>(parsed);
        }
        catch (const std::invalid_argument &)
        {
            return "Nieprawidłowy parametr: " + v[parameterIndex] + ". Podaj liczbę całkowitą.";
        }
        catch (const std::out_of_range &)
        {
            return "Nieprawidłowy parametr: " + v[parameterIndex] + ". Liczba poza zakresem.";
        }
    }

    return context->main_house_room_handler->m_satelSensorHistory->getHistoryText(limit);
}

std::string command_sensor_history::help() const
{
    std::stringstream help;
    help << "sensor history [liczba] - historia wywołań czujników ruchu Satel\n\n";
    help << "sensor all - liczba wywołań dla każdego pokoju w formacie JSON\n\n";
    help << "Parametry:\n";
    help << "\t(brak)          - ostatnie " << SatelSensorHistory::DEFAULT_LIMIT << " wpisów\n";
    help << "\t<liczba>        - ostatnie <liczba> wpisów\n\n";
    help << "Przykład:\n";
    help << "\tsensor history\n";
    help << "\tsensor history 50\n";
    help << "\tsensor all\n";
    return help.str();
}
