#pragma once

#include <map>
#include <memory>
#include <optional>
#include <set>

#include "../idom_api.h"
#include "json.hpp"
#include "light_bulb.h"
#include "room.h"
#include "../libs/circular_buffer/circular_buffer.h"
#include "../libs/blocking_queue/blocking_queue.h"
#include "../SATEL_INTEGRA/satel_sensor_history.h"

class CommandHandlerMQTT;
struct thread_context;

struct BULB_STATUS
{
    BULB_STATUS(const std::string& _name, bool _state, std::optional<uint64_t> _timestamp = std::nullopt):name(_name), state(_state), timestamp(_timestamp){};
    bool state = 0;
    std::string name;
    std::optional<uint64_t> timestamp;
    int ttl = 100;
};

class house_room_handler : public iDom_API
{
    thread_context *context;
    unsigned int m_lastNotifyUnixTime = 0;

    Circular_buffer m_circBuffSatelSensorId;

    std::set<int> m_currentCycleActiveSensors; ///< aktywne wejścia w bieżącym cyklu

public:
    std::unique_ptr<SatelSensorHistory> m_satelSensorHistory; ///< historia wywołań czujników ruchu
    BlockingQueue<BULB_STATUS> m_bulbStatus;

    std::map<int, std::map<std::string, std::vector<std::string>>> m_buttonConfig;
    static std::string m_mqttPublishTopic;

    std::map<int, std::shared_ptr<light_bulb>> m_lightingBulbMap;
    std::map<std::string, std::shared_ptr<ROOM>> m_roomMap;
    std::map<int, std::shared_ptr<ROOM>> m_satelIdMap;

    explicit house_room_handler(thread_context *context);
    ~house_room_handler();

    void loadConfig(const std::string &configPath);
    void loadButtonConfig(const std::string &configPath);

    void turnOnAllInRoom(const std::string &roomName);
    void turnOffAllInRoom(const std::string &roomName);
    void changeAllInRoom(const std::string &roomName);

    void turnOnAllBulb();
    void turnOffAllBulb();

    void turnOnBulb(const int bulbID);
    void turnOffBulb(const int bulbID);
    void turnChangeBulb(const int bulbID);

    void lockAllRoom();
    void unlockAllRoom();

    nlohmann::json getAllInfoJSON();
    nlohmann::json getInfoJSON_allON();

    void executeCommandFromMQTT(const std::string &msg);
    void executeButtonComand(const unsigned int buttonID, const std::string &action, CommandHandlerMQTT *commandMQTTptr);

    void satelSensorActive(int sensorID);

    /**
     * Wywoływana przez SATEL_INTEGRA_HANDLER przed każdą pętlą po bitach ramki.
     * Czyści zbiór aktywnych czujników bieżącego cyklu.
     */
    void beginSatelCycle();

    /**
     * Wywoływana przez SATEL_INTEGRA_HANDLER po pętli po bitach ramki.
     * Przekazuje zebrane aktywne ID do SatelSensorHistory (wykrycie zbocza 0→1).
     */
    void endSatelCycle();

    void turnOffUnexpectedBulb();

    bool isAnyoneInHouse(int minutes);

    std::string dump() const override;
};

