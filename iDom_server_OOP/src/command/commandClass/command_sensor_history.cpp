#include "command_sensor_history.h"

#include <sstream>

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

    std::size_t limit = SatelSensorHistory::DEFAULT_LIMIT;

    if (v.size() > 1)
    {
        try
        {
            int parsed = std::stoi(v[1]);
            if (parsed < 1)
                return "Podana liczba wpisów musi być większa od zera.";
            limit = static_cast<std::size_t>(parsed);
        }
        catch (const std::invalid_argument &)
        {
            return "Nieprawidłowy parametr: " + v[1] + ". Podaj liczbę całkowitą.";
        }
        catch (const std::out_of_range &)
        {
            return "Nieprawidłowy parametr: " + v[1] + ". Liczba poza zakresem.";
        }
    }

    return context->main_house_room_handler->m_satelSensorHistory->getHistoryText(limit);
}

std::string command_sensor_history::help() const
{
    std::stringstream help;
    help << "sensor history [liczba] - historia wywołań czujników ruchu Satel\n\n";
    help << "Parametry:\n";
    help << "\t(brak)          - ostatnie " << SatelSensorHistory::DEFAULT_LIMIT << " wpisów\n";
    help << "\t<liczba>        - ostatnie <liczba> wpisów\n\n";
    help << "Przykład:\n";
    help << "\tsensor history\n";
    help << "\tsensor history 50\n";
    return help.str();
}
