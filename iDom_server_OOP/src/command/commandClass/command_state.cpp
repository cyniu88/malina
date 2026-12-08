#include "command_state.h"

command_state::command_state(const std::string &name):command(name)
{
}

std::string command_state::execute(std::vector<std::string> &v, thread_context *context)
{
    std::string ret = "need parameter!\n" + help();
    if (v.size() > 1)
    {

        if (v[1] == "all")
        {
            if (v.size() > 2 && v[2] == "json")
                return context->main_iDomStatus->getAllObjectsStateJSON();
            return context->main_iDomStatus->getAllObjectsStateString();
        }
        if (v[1] not_eq "all")
        {
            return context->main_iDomStatus->getObjectStateString(v[1]);
        }

    }
    return ret;
}

std::string command_state::help() const
{
    std::stringstream help;
    help << "state all/<name> - show state" << std::endl;
    help << "state all json   - show state as JSON" << std::endl;
    return help.str();
}
