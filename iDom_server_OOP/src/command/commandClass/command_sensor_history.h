#pragma once

#include <string>
#include <vector>
#include "../command.h"

/**
 * Komenda zwracająca historię wywołań czujników ruchu Satel.
 *
 * Użycie:
 *   sensor history           - ostatnie 20 wpisów
 *   sensor history <liczba>  - ostatnie <liczba> wpisów
 *   sensor all               - liczba wywołań dla każdego pokoju w JSON
 */
class command_sensor_history : public command
{
public:
    explicit command_sensor_history(const std::string &name);
    std::string execute(std::vector<std::string> &v, thread_context *context) override;
    std::string help() const override;
};
