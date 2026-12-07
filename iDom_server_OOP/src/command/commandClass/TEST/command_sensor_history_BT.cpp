#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#include "../command_sensor_history.h"
#include "../../../iDom_server_OOP.h"
#include "../../../HOUSE/house_room_handler.h"

// ---------------------------------------------------------------------------
// Fixture
// ---------------------------------------------------------------------------
class command_sensor_history_fixture : public ::testing::Test
{
public:
    command_sensor_history_fixture()
        : m_cmd(std::make_unique<command_sensor_history>("sensor_history"))
    {
        // Bezpieczny katalog tymczasowy zamiast przewidywalnej ścieżki /tmp
        char tmpl[] = "/tmp/cmd_sensor_history_XXXXXX";
        char *dir = mkdtemp(tmpl);
        if (dir == nullptr)
            throw std::runtime_error("mkdtemp failed");
        m_tmpDir     = dir;
        m_historyPath = m_tmpDir + "/history.json";

        // Minimalny kontekst
        m_ctx.server_settings = &m_cfg;
        m_ctx.server_settings->_server.saveFilePath = "NULL";

        // Tworzymy handler bez ładowania konfiguracji pokoi —
        // tylko inicjalizujemy historię z własną ścieżką.
        m_ctx.main_house_room_handler = std::make_shared<house_room_handler>(&m_ctx);
        // Nadpisujemy ścieżkę historii na tymczasowy plik testowy
        m_ctx.main_house_room_handler->m_satelSensorHistory =
            std::make_unique<SatelSensorHistory>(m_historyPath);
    }

    ~command_sensor_history_fixture() override
    {
        std::filesystem::remove(m_historyPath);
        std::filesystem::remove(m_tmpDir);
    }

protected:
    std::unique_ptr<command_sensor_history> m_cmd;
    thread_context m_ctx;
    CONFIG_JSON m_cfg;
    std::string m_tmpDir;
    std::string m_historyPath;

    // Dodaje zdarzenie bezpośrednio do historii
    void addEvent(int id, const std::string &name, std::time_t ts = std::time(nullptr))
    {
        SatelSensorEvent ev;
        ev.sensor_id   = id;
        ev.sensor_name = name;
        ev.timestamp   = ts;
        // Wstrzykujemy przez processCycle z resolverem
        // (resetujemy stan aktywnych sensorów żeby wykryto zbocze 0→1)
        m_ctx.main_house_room_handler->m_satelSensorHistory->processCycle(
            {id},
            [&name](int /*i*/) -> std::string { return name; });
        m_ctx.main_house_room_handler->m_satelSensorHistory->processCycle(
            {},
            [](int) -> std::string { return ""; });
    }

    std::string run(std::vector<std::string> v)
    {
        return m_cmd->execute(v, &m_ctx);
    }
};

// ---------------------------------------------------------------------------
// TEST: Pusta historia
// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, EmptyHistoryMessage)
{
    auto ret = run({"sensor_history"});
    EXPECT_STREQ(ret.c_str(), "Brak zarejestrowanych wywołań czujników ruchu.");
}

// ---------------------------------------------------------------------------
// TEST: Wynik zawiera nagłówek i wpis
// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, NonEmptyHistoryContainsEntry)
{
    addEvent(12, "Salon");

    auto ret = run({"sensor_history"});
    EXPECT_THAT(ret, testing::HasSubstr("Historia wywołań czujników ruchu"));
    EXPECT_THAT(ret, testing::HasSubstr("Salon"));
    EXPECT_THAT(ret, testing::HasSubstr("ID: 12"));
}

// ---------------------------------------------------------------------------
// TEST: Domyślnie max 20 wpisów
// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, DefaultLimit20)
{
    // Dodajemy 25 zdarzeń
    for (int i = 1; i <= 25; ++i)
    {
        m_ctx.main_house_room_handler->m_satelSensorHistory->processCycle(
            {i},
            [](int id) -> std::string { return "sensor" + std::to_string(id); });
        m_ctx.main_house_room_handler->m_satelSensorHistory->processCycle(
            {},
            [](int) -> std::string { return ""; });
    }

    auto ret = run({"sensor_history"});
    // Liczymy wystąpienia "ID:" w wyniku
    std::size_t count = 0;
    std::string::size_type pos = 0;
    while ((pos = ret.find("ID:", pos)) != std::string::npos) { ++count; ++pos; }
    EXPECT_EQ(count, 20u);
}

// ---------------------------------------------------------------------------
// TEST: Parametr limitu
// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, CustomLimit)
{
    for (int i = 1; i <= 10; ++i)
    {
        m_ctx.main_house_room_handler->m_satelSensorHistory->processCycle(
            {i},
            [](int id) -> std::string { return "s" + std::to_string(id); });
        m_ctx.main_house_room_handler->m_satelSensorHistory->processCycle(
            {},
            [](int) -> std::string { return ""; });
    }

    auto ret = run({"sensor_history", "3"});
    std::size_t count = 0;
    std::string::size_type pos = 0;
    while ((pos = ret.find("ID:", pos)) != std::string::npos) { ++count; ++pos; }
    EXPECT_EQ(count, 3u);
}

// ---------------------------------------------------------------------------
// TEST: Nieprawidłowy parametr
// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, InvalidParameter)
{
    auto ret = run({"sensor_history", "abc"});
    EXPECT_THAT(ret, testing::HasSubstr("Nieprawidłowy parametr"));
}

// ---------------------------------------------------------------------------
// TEST: Nieznany czujnik wyświetlany jako "Nieznany czujnik (ID: X)"
// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, UnknownSensorDisplayed)
{
    m_ctx.main_house_room_handler->m_satelSensorHistory->processCycle(
        {99},
        [](int /*id*/) -> std::string { return "Nieznany czujnik"; });

    auto ret = run({"sensor_history"});
    EXPECT_THAT(ret, testing::HasSubstr("Nieznany czujnik"));
    EXPECT_THAT(ret, testing::HasSubstr("ID: 99"));
}

// ---------------------------------------------------------------------------
// TEST: Wyniki posortowane od najnowszego
// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, ResultsSortedNewestFirst)
{
    // Dodajemy sensory z małym odstępem czasu — sprawdzamy kolejność ID
    addEvent(1, "Pokój1");
    addEvent(2, "Pokój2");
    addEvent(3, "Pokój3");

    auto ret = run({"sensor_history"});

    auto pos1 = ret.find("ID: 1)");
    auto pos2 = ret.find("ID: 2)");
    auto pos3 = ret.find("ID: 3)");

    ASSERT_NE(pos1, std::string::npos);
    ASSERT_NE(pos2, std::string::npos);
    ASSERT_NE(pos3, std::string::npos);

    // Najnowszy (ID:3) powinien być przed starszymi
    EXPECT_LT(pos3, pos2);
    EXPECT_LT(pos2, pos1);
}

// ---------------------------------------------------------------------------
// TEST: help() zwraca opis komendy
// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, HelpContainsDescription)
{
    auto help = m_cmd->help();
    EXPECT_THAT(help, testing::HasSubstr("sensor_history"));
    EXPECT_THAT(help, testing::HasSubstr("historia"));
}
