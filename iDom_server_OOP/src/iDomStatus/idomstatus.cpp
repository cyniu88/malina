#include "idomstatus.h"
#include "../functions/functions.h"

void iDomSTATUS::addObject(const std::string &name, STATE st)
{
    std::lock_guard<std::mutex> lock(m_lockGuard);
    m_stateMAP.insert(std::make_pair(name, st));
}

void iDomSTATUS::setObjectState(const std::string &name, STATE st)
{
    std::lock_guard<std::mutex> lock(m_lockGuard);
    auto i = m_stateMAP.find(name);
    if (i not_eq m_stateMAP.end())
    {
        i->second = st;
    }
    else
    {
        m_stateMAP.insert(std::make_pair(name, st));
    }
}

STATE iDomSTATUS::getObjectState(const std::string &name) const
{
    std::lock_guard<std::mutex> lock(m_lockGuard);

    if (auto i = m_stateMAP.find(name); i not_eq m_stateMAP.end()) {
        return i->second;
    }
    return STATE::UNKNOWN;
}

std::string iDomSTATUS::getObjectStateString(const std::string &name) const
{
    std::stringstream dataStr;
    std::lock_guard<std::mutex> lock(m_lockGuard);

    if (auto i = m_stateMAP.find(name); i not_eq m_stateMAP.end()) {
        dataStr << i->second;
        return dataStr.str();
    }
    dataStr << STATE::UNKNOWN << " " << name;
    return dataStr.str();
}

std::string iDomSTATUS::getAllObjectsStateString() const
{
    std::stringstream st;
    st << "state: ";
    std::lock_guard<std::mutex> lock(m_lockGuard);
    for (const auto &elm : m_stateMAP)
    {
        st << elm.first << "=";
        st << elm.second << " ";
    }
    // shortcut solution for buderus
    st << "burnGas=";
    auto heating = useful_F::myStaticCtx->ptr_buderus->isHeatingActiv();
    if (heating == true)
    {
        st << STATE::ACTIVE;
        st << " burnGasStartTime="
           << useful_F::myStaticCtx->ptr_buderus->getHeatingStartTime() << ' ';
    }
    else
        st << STATE::DEACTIVE << ' ';
    return st.str();
}

std::string iDomSTATUS::getAllObjectsStateJSON() const
{
    std::stringstream st;
    st << "{\n";
    std::lock_guard<std::mutex> lock(m_lockGuard);
    for (const auto &elm : m_stateMAP)
    {
        st << "  \"" << elm.first << "\": \"" << elm.second << "\",\n";
    }
    // shortcut solution for buderus
    auto heating = useful_F::myStaticCtx->ptr_buderus->isHeatingActiv();
    if (heating == true)
    {
        st << "  \"burnGas\": \"" << STATE::ACTIVE << "\",\n";
        st << "  \"burnGasStartTime\": " << useful_F::myStaticCtx->ptr_buderus->getHeatingStartTime() << "\n";
    }
    else
    {
        st << "  \"burnGas\": \"" << STATE::DEACTIVE << "\"\n";
    }
    st << "}";
    return st.str();
}
