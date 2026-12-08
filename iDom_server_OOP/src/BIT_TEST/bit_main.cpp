#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <chrono>
#include <filesystem>
#include <thread>

#include "../iDomTools/test/iDomTools_fixture.h"
#include "../TASKER/tasker.h"
#include "../src/blockQueue/blockqueue.h"
#include "../src/recuperator/recuperator.h"

class bit_fixture : public iDomTOOLS_ClassTest
{
protected:
    struct sockaddr_in server;
    int v_socket;
    CONFIG_JSON testCS;
    const char *ipAddress = "127.0.0.1";
    void start_iDomServer();
    void crypto(std::string &toEncrypt, std::string &key, bool encrypted);

    std::unique_ptr<TASKER> bit_Tasker;
    std::array<Thread_array_struc, iDomConst::MAX_CONNECTION> thread_array;
    std::string send_receive(int socket, std::string msg, std::string key, bool crypt = true);

    // Uruchamia serwer i zwraca połączony (ale niezalogowany) socket.
    // Używaj gdy testujesz zachowanie przed wymianą klucza.
    int connectRaw()
    {
        start_iDomServer();
        struct sockaddr_in serwer = {.sin_family = AF_INET, .sin_port = htons(8833)};
        inet_pton(serwer.sin_family, ipAddress, &serwer.sin_addr);
        const int s = socket(serwer.sin_family, SOCK_STREAM, 0);
        sleep(1);
        EXPECT_EQ(connect(s, reinterpret_cast<struct sockaddr *>(&serwer), sizeof(serwer)), 0);
        m_activeSocket = s;
        return s;
    }

    // Uruchamia serwer, nawiązuje połączenie TCP, wymienia klucz i loguje ROOT.
    // Zwraca deskryptor socketu gotowego do wydawania komend.
    int connectAndLogin()
    {
        start_iDomServer();
        struct sockaddr_in serwer = {.sin_family = AF_INET, .sin_port = htons(8833)};
        inet_pton(serwer.sin_family, ipAddress, &serwer.sin_addr);
        const int s = socket(serwer.sin_family, SOCK_STREAM, 0);
        sleep(1);
        const int connectStatus = connect(s, reinterpret_cast<struct sockaddr *>(&serwer), sizeof(serwer));
        EXPECT_EQ(connectStatus, 0);
        m_activeSocket = s;
        m_lastKey = useful_F::RSHash();
        send_receive(s, m_lastKey, m_lastKey);
        std::string toCheck = send_receive(s, "ROOT", m_lastKey);
        EXPECT_STREQ(toCheck.c_str(), "OK you are ROOT");
        return s;
    }

    // Zamyka socket i zatrzymuje serwer – wywołaj na końcu każdego testu TCP.
    // TearDown() zrobi to samo awaryjnie jeśli test przerwie się wyjątkiem.
    void disconnectAndStop(int s)
    {
        close(s);
        shutdown(s, SHUT_RDWR);
        m_activeSocket = -1;
        useful_F::workServer = false;
        std::this_thread::sleep_for(1.5s);
    }

    std::string m_lastKey; // klucz sesji ustawiony przez connectAndLogin()
    int m_activeSocket = -1; // socket otwarty przez connectRaw/connectAndLogin

    // TearDown() gwarantuje zatrzymanie serwera po każdym teście,
    // nawet gdy test kończy się przez wyjątek (EXPECT_ANY_THROW itp.).
    // Bez tego wątek serwera żyje po zniszczeniu bit_Tasker → heap-use-after-free.
    void TearDown() override
    {
        if (m_activeSocket >= 0)
        {
            close(m_activeSocket);
            shutdown(m_activeSocket, SHUT_RDWR);
            m_activeSocket = -1;
        }
        useful_F::workServer = false;
        useful_F::go_while = false;
        std::this_thread::sleep_for(1.5s);
    }

    bit_fixture() : v_socket(0),
                    bit_Tasker(std::make_unique<TASKER>(&test_context))

    {
        test_context.mqttHandler = std::make_unique<MQTT_mosquitto>("cyniu-BIT");
        test_context.m_threadPool = std::make_unique<ThreadPool>(14, 20, ThreadPool::EnqueueMode::Blocking);
        test_context.ptr_buderus = std::make_unique<BUDERUS>();
        for (size_t i = 0; i < thread_array.size(); ++i)
        {
            thread_array[i].thread_name = "  -empty-  ";
            thread_array[i].thread_socket = 0;
        }
        test_context.ptr_MPD_info = std::make_unique<MPD_info>();
        test_context.main_THREAD_arr = &thread_array;
        test_context.server_settings = &testCS;
        test_context.server_settings->_server.encrypted = true;
        test_context.server_settings->_fb_viber.viberReceiver = {"test1", "test2};"};
        test_context.server_settings->_fb_viber.viberSender = "testViberSender";

        test_context.main_iDomStatus = std::make_unique<iDomSTATUS>();
        test_context.main_REC = std::make_shared<RADIO_EQ_CONTAINER>(&test_context);
        test_context.main_iDomTools = std::make_shared<iDomTOOLS>(&test_context);
        test_context.server_settings->_recuperation.MQTT_SENSOR_TOPIC = "iDom-client/comfoconnect/sensor";
        test_context.server_settings->_recuperation.MQTT_CONTROL_TOPIC = "iDom-client/comfoconnect/control";
        test_context.m_recuperator = std::make_unique<Recuperator>(&test_context);
        test_context.server_settings->_server.PORT = 8833;
        test_context.server_settings->_server.SERVER_IP = "127.0.0.1";
        test_context.server_settings->_runThread.SATEL = true;
        test_context.server_settings->_command = nlohmann::json::parse(R"({
        "lock":["jedna komenda", "druga komenda"],
        "unlock":["jedna komenda unlock", "druga komenda unlock"],
        "sunrise":{
            "lock": ["sjedna komenda sunrise lock", "sdruga komenda sunrise lock"],
            "unlock": ["sjedna komenda sunrise unlock", "sdruga komenda sunrise unlock"]
        },
        "sunset":{
            "unlock": ["sjedna komenda sunset unlock", "sdruga komenda sunset unlock"],
            "lock": ["sjedna komenda sunset lock", "sdruga komenda sunset lock"]
        }
    })");
    }
};

void bit_fixture::crypto(std::string &toEncrypt, std::string &key, bool encrypted)
{
    if (!encrypted)
    {
        return;
    }
    unsigned int keySize = key.size() - 1;

    for (char &i : toEncrypt)
    {
        if (keySize == 0)
            keySize = key.size() - 1;
        else
            --keySize;
        i ^= key[keySize];
    }
}
void bit_fixture::start_iDomServer()
{
    useful_F::workServer = true; // włącz nasluchwianie servera
    useful_F::go_while = true;
    auto t = std::thread(&useful_F::startServer, &test_context, bit_Tasker.get());
    t.detach();
    std::cout << "EXIT bit_fixture::start_iDomServer()" << std::endl;
}

std::string bit_fixture::send_receive(int socket, std::string msg, std::string key, bool crypt)
{
    char buffer_new[10000];
    std::string ret;
    std::string ok = "ok";

    std::cout << " wysłałem: " << msg << std::endl;
    crypto(msg, key, crypt);
    send(socket, msg.c_str(), msg.size(), 0);
    ssize_t size = recv(socket, buffer_new, sizeof(buffer_new), 0);
    for (ssize_t i = 0; i < size; ++i)
    {
        ret.push_back(buffer_new[i]);
    }
    crypto(ret, key, crypt);
    std::cout << " w połowie " << ret << std::endl;
    ssize_t sizeRec = static_cast<ssize_t>(std::stoul(ret));
    ret.clear();

    crypto(ok, key, crypt);
    send(socket, ok.c_str(), ok.size(), 0);

    size = recv(socket, buffer_new, sizeof(buffer_new), 0);

    while (size not_eq sizeRec)
    {
        std::cout << " w while: " << size << " recSize: " << sizeRec << std::endl;
        size += recv(socket, buffer_new, sizeof(buffer_new), 0);
    }

    EXPECT_EQ(size, sizeRec);
    for (ssize_t i = 0; i < size; ++i)
    {
        ret.push_back(buffer_new[i]);
    }
    crypto(ret, key, crypt);
    std::cout << " kończymy z " << ret << std::endl;
    return ret;
}

TEST_F(bit_fixture, socket_heandle_command)
{
    const int s = connectAndLogin();
    std::string toCheck;

    std::cout << "odebrano5: " << send_receive(s, "help", m_lastKey) << std::endl;
    std::cout << " CYNIIIIIIIIII start nowy test "<< std::endl <<  test_context.m_threadPool->printThreadNames() << std::endl;
    toCheck = send_receive(s, "exit", m_lastKey);
    std::cout << " CYNIIIIIIIIII start nowy test "<< std::endl <<  test_context.m_threadPool->printThreadNames() << std::endl;
    std::cout << "odebrano8: " << toCheck << std::endl;
    EXPECT_THAT(toCheck.c_str(), testing::HasSubstr("END"));

    disconnectAndStop(s);

    toCheck = test_context.iDomAlarm.showAlarm();
    EXPECT_STREQ(toCheck.c_str(), "88756: 433MHz equipment not found first\n");
}

TEST_F(bit_fixture, socket_heandle_command_JSON)
{
    std::cout << " CYNIIIIIIIIII start nowy test "<< std::endl <<  test_context.m_threadPool->printThreadNames() << std::endl;
    const int s = connectAndLogin();
    std::string toCheck;

    std::cout << "odebrano5: " << send_receive(s, R"(JSON{"command":"help iDom"})", m_lastKey) << std::endl;

    toCheck = send_receive(s, "exit", m_lastKey);
    std::cout << "odebrano8: " << toCheck << std::endl;
    EXPECT_THAT(toCheck.c_str(), testing::HasSubstr("END"));

    disconnectAndStop(s);

    toCheck = test_context.iDomAlarm.showAlarm();
    EXPECT_STREQ(toCheck.c_str(), "88756: 433MHz equipment not found first\n");
}

TEST_F(bit_fixture, socket_handle_corrupted_json_command)
{
    const int s = connectAndLogin();
    std::string toCheck;

    toCheck = send_receive(s, R"(JSON{"command":"help iDom","context":{"test":)", m_lastKey);
    EXPECT_EQ(toCheck, "error parsing JSON");

    toCheck = send_receive(s, "exit", m_lastKey);
    EXPECT_THAT(toCheck, testing::HasSubstr("END"));

    disconnectAndStop(s);
}

TEST_F(bit_fixture, socket_handle_empty_json_command)
{
    const int s = connectAndLogin();
    std::string toCheck;

    toCheck = send_receive(s, "JSON{}", m_lastKey);
    EXPECT_EQ(toCheck, "empty command3");

    toCheck = send_receive(s, "exit", m_lastKey);
    EXPECT_THAT(toCheck, testing::HasSubstr("END"));

    disconnectAndStop(s);
}

TEST_F(bit_fixture, socket_handle_short_plain_command)
{
    const int s = connectAndLogin();
    std::string toCheck;

    toCheck = send_receive(s, "x", m_lastKey);
    EXPECT_THAT(toCheck, testing::HasSubstr("unknown command: x"));

    toCheck = send_receive(s, "exit", m_lastKey);
    EXPECT_THAT(toCheck, testing::HasSubstr("END"));

    disconnectAndStop(s);
}

TEST_F(bit_fixture, socket_handle_command_missing_arguments)
{
    const int s = connectAndLogin();
    std::string toCheck;

    toCheck = send_receive(s, "recuperator set", m_lastKey);
    EXPECT_THAT(toCheck, testing::HasSubstr("not enough arguments"));

    toCheck = send_receive(s, "exit", m_lastKey);
    EXPECT_THAT(toCheck, testing::HasSubstr("END"));

    disconnectAndStop(s);
}

TEST_F(bit_fixture, socket_heandle_command_lock)
{
    const int s = connectAndLogin();
    std::string toCheck;

    std::cout << "odebrano5: " << send_receive(s, "iDom lock", m_lastKey) << std::endl;

    toCheck = send_receive(s, "exit", m_lastKey);
    std::cout << "odebrano8: " << toCheck << std::endl;
    EXPECT_THAT(toCheck.c_str(), testing::HasSubstr("END"));

    disconnectAndStop(s);

    toCheck = test_context.iDomAlarm.showAlarm();
    EXPECT_STREQ(toCheck.c_str(), "88756: 433MHz equipment not found first\n");
}

TEST_F(bit_fixture, socket_close_server_command)
{
    const int s = connectAndLogin();
    std::string toCheck;

    EXPECT_TRUE(useful_F::workServer);
    toCheck = send_receive(s, "program stop", m_lastKey);
    std::cout << "odebrano8: " << toCheck << std::endl;
    EXPECT_THAT(toCheck.c_str(), testing::HasSubstr("CLOSE"));

    close(s);
    shutdown(s, SHUT_RDWR);
    m_activeSocket = -1;
    std::this_thread::sleep_for(1.5s);
    EXPECT_FALSE(useful_F::workServer);
    EXPECT_EQ(test_context.iDomProgramState, iDomStateEnum::CLOSE);
}

TEST_F(bit_fixture, socket_reload_server_command)
{
    const int s = connectAndLogin();
    std::string toCheck;

    EXPECT_TRUE(useful_F::workServer);
    toCheck = send_receive(s, "program reload hard", m_lastKey);
    std::cout << "odebrano8: " << toCheck << std::endl;
    EXPECT_THAT(toCheck.c_str(), testing::HasSubstr("CLOSE"));

    close(s);
    shutdown(s, SHUT_RDWR);
    m_activeSocket = -1;
    std::this_thread::sleep_for(1.5s);
    EXPECT_FALSE(useful_F::workServer);
    EXPECT_EQ(test_context.iDomProgramState, iDomStateEnum::HARD_RELOAD);
}

TEST_F(bit_fixture, socket_reboot_rasp_command)
{
    const int s = connectAndLogin();
    std::string toCheck;

    EXPECT_TRUE(useful_F::workServer);
    toCheck = send_receive(s, "program raspberry reboot", m_lastKey);
    std::cout << "odebrano8: " << toCheck << std::endl;
    EXPECT_THAT(toCheck.c_str(), testing::HasSubstr("command done with exitcode: 0"));

    close(s);
    shutdown(s, SHUT_RDWR);
    m_activeSocket = -1;
    std::this_thread::sleep_for(1.5s);
    EXPECT_FALSE(useful_F::workServer);
}

TEST_F(bit_fixture, socket_wrong_key_after_while)
{
    const int s = connectAndLogin();
    std::string toCheck;

    std::cout << "odebrano5: " << send_receive(s, "help", m_lastKey) << std::endl;

    EXPECT_ANY_THROW(send_receive(s, "test", "fake"));

    disconnectAndStop(s);
}

TEST_F(bit_fixture, socket_send_key_fast_disconnect)
{
    const int s = connectRaw();

    std::string key = useful_F::RSHash();
    std::string msgKey(key);
    crypto(msgKey, key, true);
    int r = send(s, msgKey.c_str(), msgKey.size(), 0);

    disconnectAndStop(s);
    EXPECT_EQ(r, static_cast<int>(key.size()));
}

TEST_F(bit_fixture, socket_connection_wrong_key_fast_disconnect)
{
    const int s = connectRaw();

    std::string fakeKey = "fake";
    int r = send(s, fakeKey.c_str(), fakeKey.size(), 0);
    EXPECT_EQ(r, 4);

    disconnectAndStop(s);
}

TEST_F(bit_fixture, socket_connection_wrong_key)
{
    // Ten test sprawdza odrzucenie złego klucza na etapie handshake
    // (przed zalogowaniem ROOT) – używa connectRaw().
    const int s = connectRaw();

    auto key = useful_F::RSHash();
    std::string fakeKey = key + "fake";       // zła długość – serwer powinien odrzucić
    std::string toCheck = send_receive(s, fakeKey, key);
    std::cout << "odebrano: " << toCheck << std::endl;
    EXPECT_STREQ(toCheck.c_str(), "\nFAIL\n");

    disconnectAndStop(s);
}

TEST_F(bit_fixture, socket_connection_http)
{
    // Ten test wysyła surowe HTTP bez wymiany klucza – używa connectRaw().
    const int s = connectRaw();

    std::string httpMsg = R"(
 POST /dupa HTTP/1.1
Host: cyniu88.no-ip.pl:8833
User-Agent: ESP8266HTTPClient
Accept-Encoding: identity;q=1,chunked;q=0.1,*;q=0
Connection: keep-alive
Content-Type: iDom/logging
Content-Length: 43

{"msg":"start Rolet Rydzyka","millis":9899}

)";
    send(s, httpMsg.c_str(), httpMsg.size(), 0);

    std::this_thread::sleep_for(100ms);
    char buffer_new[10000];
    auto recC = recv(s, buffer_new, sizeof(buffer_new), 0);
    std::cout << "!!! odebrano: size " << recC << "###" << std::endl;

    std::string toCheck;
    for (int i = 0; i < recC; ++i)
        toCheck.push_back(buffer_new[i]);
    std::cout << "odebrano: " << toCheck << std::endl;
    EXPECT_THAT(toCheck, ::testing::HasSubstr("HTTP/1.1 200 OK"));

    disconnectAndStop(s);
}

TEST_F(bit_fixture, buderus_mqtt_command_from_boiler)
{

    EXPECT_FALSE(test_context.ptr_buderus->isHeatingActiv());

    test_context.mqttHandler->putToReceiveQueue("iDom-client/buderus/ems-esp/heating_active", "1");
    bit_Tasker->runTasker();
    EXPECT_TRUE(test_context.ptr_buderus->isHeatingActiv());

    test_context.mqttHandler->putToReceiveQueue("iDom-client/buderus/ems-esp/heating_active", "0");
    bit_Tasker->runTasker();
    EXPECT_FALSE(test_context.ptr_buderus->isHeatingActiv());

    test_context.mqttHandler->putToReceiveQueue("iDom-client/buderus/ems-esp/heating_active", "1");
    bit_Tasker->runTasker();
    EXPECT_TRUE(test_context.ptr_buderus->isHeatingActiv());

    test_context.mqttHandler->putToReceiveQueue("iDom-client/buderus/ems-esp/heating_active", "offline");
    bit_Tasker->runTasker();
    EXPECT_FALSE(test_context.ptr_buderus->isHeatingActiv());
    /////////////////////////////////  boiler data //////////////////////////////////////////////////////
    std::string test_boilerData = R"({"heatingActive":"off","tapwaterActive":"off","selFlowTemp":5,"selBurnPow":0,"curBurnPow":0,"heatingPumpMod":0,"outdoorTemp":11.9,"curFlowTemp":23.5,"burnGas":"off","flameCurr":0,"heatingPump":"off","fanWork":"off","ignWork":"off","heatingActivated":"on","heatingTemp":35,"pumpModMax":100,"pumpModMin":10,"pumpDelay":3,"burnMinPeriod":10,"burnMinPower":0,"burnMaxPower":71,"boilHystOn":-6,"boilHystOff":6,"burnStarts":3721,"burnWorkMin":372217,"heatWorkMin":337732,"UBAuptime":1683134,"serviceCode":"0H","serviceCodeNumber":203,"lastCode":"6L(229) 23.12.2021 20:24","maintenanceMessage":"-","maintenance":"off"})";

    test_context.mqttHandler->putToReceiveQueue("iDom-client/buderus/ems-esp/boiler_data", test_boilerData);
    bit_Tasker->runTasker();
    auto ret = test_context.ptr_buderus->getDump();
    std::cout << ret << std::endl;
    EXPECT_EQ(test_context.ptr_buderus->getOutdoorTemp(), 11.9);
    EXPECT_THAT(ret, ::testing::HasSubstr("1683134"));

    /////////////////////////////////  boiler data ww //////////////////////////////////////////////////////
    std::string test_boilerData_ww = R"({"wWComfort":"Eco","wWSelTemp":60,"wWSetTemp":10,"wWDisinfectionTemp":70,"wWType":"buffer","wWChargeType":"3-way valve","wWCircPump":"on","wWCircPumpMode":"continuous","wWCirc":"off","wWCurTemp":64,"wWCurTemp2":64,"wWCurFlow":0,"wWStorageTemp2":64,"wWActivated":"on","wWOneTime":"off","wWDisinfecting":"off","wWCharging":"off","wWRecharging":"off","wWTempOK":"on","wWActive":"off","wWHeat":"off","wWStarts":1762,"wWMaxPower":100,"wWWorkM":34502})";

    test_context.mqttHandler->putToReceiveQueue("iDom-client/buderus/ems-esp/boiler_data_ww", test_boilerData_ww);
    bit_Tasker->runTasker();
    ret = test_context.ptr_buderus->getDump();
    std::cout << ret << std::endl;
    EXPECT_EQ(test_context.ptr_buderus->getBoilerTemp(), 64);

    test_context.mqttHandler->putToReceiveQueue("iDom-client/buderus/ems-esp/thermostat_data",
                                                R"({"some":"data"})");
    bit_Tasker->runTasker();
    ret = test_context.ptr_buderus->getDump();
    std::cout << ret << std::endl;
    EXPECT_THAT(ret, ::testing::HasSubstr(R"(some":)"));
}

TEST_F(bit_fixture, buderus_mqtt_command_from_boiler_wrong_json_format)
{
    /////////////////////////////////  boiler data //////////////////////////////////////////////////////
    std::string test_boilerData = "not json";
    test_context.mqttHandler->putToReceiveQueue("iDom-client/buderus/ems-esp/boiler_data", test_boilerData);
    bit_Tasker->runTasker();
    auto ret = test_context.ptr_buderus->getDump();
    std::cout << ret << std::endl;
    ret = test_context.iDomAlarm.showAlarm();
    EXPECT_THAT(ret, ::testing::HasSubstr("buderus boile_data - wrong JSON format!"));
}

TEST_F(bit_fixture, tasker_no_action)
{
    EXPECT_EQ(256, bit_Tasker->runTasker());
}

TEST_F(bit_fixture, mqtt_command)
{
    blockQueue testMPD_Q;
    testMPD_Q._clearAll();
    test_context.mqttHandler->putToReceiveQueue("iDom-client/command", "MPD volume up");
    bit_Tasker->runTasker();
    EXPECT_EQ(1, testMPD_Q._size());
    EXPECT_EQ(testMPD_Q._get(), MPD_COMMAND::VOLUP);
}

TEST_F(bit_fixture, mqtt_command_shed)
{
    try {
        test_context.lusina.shedConfJson = nlohmann::json::parse(R"({
    "deepSleep":true,
    "howLongDeepSleep":177,
    "fanON":false})");
    } catch (const nlohmann::json::exception& e) {
        std::cerr << "JSON parsing error: " << e.what() << std::endl;
        test_context.lusina.shedConfJson = nlohmann::json::object(); // Default to empty JSON object
    }
  //  bit_Tasker->runTasker();

    // Simulate receiving MQTT data for shed conditions.
    test_context.mqttHandler->putToReceiveQueue("iDom-client/shed/put", R"({"temperatura":20.85000038, "podłoga":44, "ciśnienie":971.899231,"wilgotność":53.17382813,"millis":15273,"acdc":3.896484375,"log":"Found BME280 sensor! Couldn't find PCF8574","fanON":false})");
    bit_Tasker->runTasker();
    // Verify the updated averages for shed conditions.
    // Expected average temperature: 20.85000038
    EXPECT_NEAR(test_context.lusina.shedFloor.average(), 44.00, 1e-4);
    // Expected average pressure: 971.899231
    EXPECT_NEAR(test_context.lusina.shedPres.average(), 971.899231, 1e-4);
    // Expected average humidity: 53.17382813
    EXPECT_NEAR(test_context.lusina.shedHum.average(), 53.17382813, 1e-4);
    // Expected average battery voltage: 3.896484375
    EXPECT_NEAR(test_context.lusina.acdc.average(), 3.896484375, 1e-4);
    EXPECT_NEAR(test_context.lusina.shedTemp.average(), 20.85000038, 1e-4);
}

TEST_F(bit_fixture, start_iDom_unlock_lock)
{
    EXPECT_FALSE(test_context.satelIntegraHandler->getSatelPTR()->isAlarmArmed());
    test_context.main_iDomTools->unlockHome();
    EXPECT_FALSE(test_context.satelIntegraHandler->getSatelPTR()->isAlarmArmed());
    test_context.main_iDomTools->lockHome();
    EXPECT_TRUE(test_context.satelIntegraHandler->getSatelPTR()->isAlarmArmed());
    test_context.main_iDomTools->unlockHome();
    EXPECT_FALSE(test_context.satelIntegraHandler->getSatelPTR()->isAlarmArmed());
}

TEST_F(bit_fixture, recuperation_base)
{
    test_context.mqttHandler->putToReceiveQueue("iDom-client/comfoconnect/sensor/wilgotnosc", "45");
    bit_Tasker->runTasker();
    test_context.mqttHandler->putToReceiveQueue("iDom-client/comfoconnect/sensor/wilgotnosc", "46");
    bit_Tasker->runTasker();
    test_context.mqttHandler->putToReceiveQueue("iDom-client/comfoconnect/sensor/wilgotnosc2", "46");
    bit_Tasker->runTasker();
    std::cout << "event: " << test_context.myEventHandler.run("recuperation")->getEvent() << std::endl;

    auto resultData = test_context.m_recuperator->getData();

    EXPECT_EQ(std::any_cast<float>(resultData["recuperator"]["wilgotnosc"].value()), 45.5);
    EXPECT_EQ(resultData["recuperator"].size(), 2);

    test_context.mqttHandler->putToReceiveQueue("iDom-client/comfoconnect/sensor/wilgotnosc", "25");
    bit_Tasker->runTasker();
    test_context.mqttHandler->putToReceiveQueue("iDom-client/comfoconnect/sensor/wilgotnosc", "75");
    bit_Tasker->runTasker();

    resultData = test_context.m_recuperator->getData();

    EXPECT_NEAR(std::any_cast<float>(resultData["recuperator"]["wilgotnosc"].value()), 48.666698, 1e-4);
    EXPECT_EQ(resultData["recuperator"].size(), 2);

    auto dane = test_context.m_recuperator->getData();
    std::cout << "wilgotnosc: " << std::any_cast<float>(dane["recuperator"]["wilgotnosc"].value()) << std::endl;
    std::cout << "wilgotnosc2: " << std::any_cast<float>(dane["recuperator"]["wilgotnosc2"].value()) << std::endl;
}


// TEST_F(bit_fixture, start_iDom_server_when_alamr_armed)
// {
   
// }

TEST_F(bit_fixture, light_room_statss_wrong_command_via_tcp)
{
    std::string bulbCfg("../config/bulb_config.json");
    test_context.main_house_room_handler->loadConfig(bulbCfg);

    const int s = connectAndLogin();

    // "light room statss" (podwójne 's') — v.at(3) rzuca std::out_of_range,
    // serwer powinien zwrocic blad i kontynuowac dzialanie (nie zamykac polaczenia)
    std::string toCheck = send_receive(s, "light room statss", m_lastKey);
    std::cout << "light room statss ret: " << toCheck << std::endl;

    EXPECT_THAT(toCheck, testing::HasSubstr("error"));
    EXPECT_TRUE(useful_F::workServer);

    toCheck = send_receive(s, "exit", m_lastKey);
    EXPECT_THAT(toCheck, testing::HasSubstr("END"));

    disconnectAndStop(s);
}

TEST_F(bit_fixture, sensor_history_command_via_tcp)
{
    const auto historyPath = std::filesystem::temp_directory_path() /
                             ("bit_sensor_history_" +
                              std::to_string(std::chrono::steady_clock::now()
                                                 .time_since_epoch()
                                                 .count()) +
                              ".json");
    test_context.main_house_room_handler->m_satelSensorHistory =
        std::make_unique<SatelSensorHistory>(historyPath.string());
    test_context.main_house_room_handler->m_satelSensorHistory->processCycle(
        {123}, [](int) { return std::string("BIT test sensor"); });

    const int s = connectAndLogin();
    const std::string toCheck = send_receive(s, "sensor history", m_lastKey);

    EXPECT_THAT(toCheck, testing::HasSubstr("Historia wywołań czujników ruchu"));
    EXPECT_THAT(toCheck, testing::HasSubstr("BIT test sensor"));
    EXPECT_THAT(toCheck, testing::HasSubstr("ID: 123"));

    const std::string exitResponse = send_receive(s, "exit", m_lastKey);
    EXPECT_THAT(exitResponse, testing::HasSubstr("END"));
    disconnectAndStop(s);

    std::filesystem::remove(historyPath);
}
