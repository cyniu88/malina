#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <array>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <format>
#include <stdexcept>
#include <string>
#include <vector>

#include "../command_sensor_history.h"
#include "../../../iDom_server_OOP.h"
#include "../../../HOUSE/house_room_handler.h"

// ---------------------------------------------------------------------------
// Dedykowany wyjątek dla błędów infrastruktury testowej
// ---------------------------------------------------------------------------
struct TempDirError : std::runtime_error
{
    using std::runtime_error::runtime_error;
};

// ---------------------------------------------------------------------------
// Fixture
// ---------------------------------------------------------------------------
class command_sensor_history_fixture : public ::testing::Test
{
public:
    command_sensor_history_fixture()
    {
        // Bezpieczny katalog tymczasowy — mkdtemp tworzy z uprawnieniami 0700
        const auto base = std::filesystem::temp_directory_path() / "cmd_sens_hist_XXXXXX";
        std::array<char, 64> tmpl{};
        const std::string s = base.string();
        std::copy(s.begin(), s.end(), tmpl.begin());

        const char *dir = mkdtemp(tmpl.data());
        if (dir == nullptr)
            throw TempDirError("mkdtemp failed");
        m_tmpDir      = dir;
        m_historyPath = m_tmpDir + "/history.json";

        // Minimalny kontekst
        m_ctx.server_settings = &m_cfg;
        m_ctx.server_settings->_server.saveFilePath = "NULL";

        m_ctx.main_house_room_handler = std::make_shared<house_room_handler>(&m_ctx);
        m_ctx.main_house_room_handler->m_satelSensorHistory =
            std::make_unique<SatelSensorHistory>(m_historyPath);
    }

    ~command_sensor_history_fixture() override
    {
        std::filesystem::remove(m_historyPath);
        std::filesystem::remove(m_tmpDir);
    }

private:
    std::unique_ptr<command_sensor_history> m_cmd{
        std::make_unique<command_sensor_history>("sensor history")};
    thread_context m_ctx{};
    CONFIG_JSON    m_cfg{};
    std::string    m_tmpDir;
    std::string    m_historyPath;

protected:
    std::string help() { return m_cmd->help(); }

protected:
    // Dodaje zdarzenie bezpośrednio do historii
    void addEvent(int id, const std::string &name,
                  std::time_t ts = std::chrono::system_clock::to_time_t(
                      std::chrono::system_clock::now()))
    {
        (void)ts; // timestamp ustawiany przez processCycle
        m_ctx.main_house_room_handler->m_satelSensorHistory->processCycle(
            {id}, [&name](int) { return name; });
        m_ctx.main_house_room_handler->m_satelSensorHistory->processCycle(
            {}, [](int) { return std::string{}; });
    }

    std::string run(std::vector<std::string> v)
    {
        return m_cmd->execute(v, &m_ctx);
    }

    SatelSensorHistory &history()
    {
        return *m_ctx.main_house_room_handler->m_satelSensorHistory;
    }
};

// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, EmptyHistoryMessage)
{
    auto ret = run({"sensor history"});
    EXPECT_STREQ(ret.c_str(), "Brak zarejestrowanych wywołań czujników ruchu.");
}

TEST_F(command_sensor_history_fixture, SensorAllReturnsEmptyJsonObjectForEmptyHistory)
{
    auto ret = run({"sensor", "all"});
    EXPECT_EQ(nlohmann::json::parse(ret), nlohmann::json::object());
}

TEST_F(command_sensor_history_fixture, SensorAllCountsEveryOccurrenceByRoomName)
{
    for (int i = 0; i < 25; ++i)
        addEvent(i + 1, i % 2 == 0 ? "Salon" : "Kuchnia");

    const auto ret = run({"sensor", "all"});
    const auto counts = nlohmann::json::parse(ret);

    ASSERT_TRUE(counts.is_object());
    ASSERT_EQ(counts.size(), 2u);
    EXPECT_EQ(counts.at("Salon"), 13);
    EXPECT_EQ(counts.at("Kuchnia"), 12);
}

TEST_F(command_sensor_history_fixture, SensorAllReturnsIndentedJson)
{
    addEvent(1, "Salon");

    const auto ret = run({"sensor", "all"});

    EXPECT_THAT(ret, testing::HasSubstr("\n    \"Salon\": 1\n"));
}

// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, NonEmptyHistoryContainsEntry)
{
    addEvent(12, "Salon");

    auto ret = run({"sensor history"});
    EXPECT_THAT(ret, testing::HasSubstr("Historia wywołań czujników ruchu"));
    EXPECT_THAT(ret, testing::HasSubstr("Salon"));
    EXPECT_THAT(ret, testing::HasSubstr("ID: 12"));
}

// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, DefaultLimit20)
{
    for (int i = 1; i <= 25; ++i)
    {
        history().processCycle(
            {i}, [](int id) { return std::format("sensor{}", id); });
        history().processCycle(
            {}, [](int) { return std::string{}; });
    }

    auto ret = run({"sensor history"});
    std::size_t count = 0;
    std::string::size_type pos = 0;
    while ((pos = ret.find("ID:", pos)) != std::string::npos) { ++count; ++pos; }
    EXPECT_EQ(count, 20u);
}

// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, CustomLimit)
{
    for (int i = 1; i <= 10; ++i)
    {
        history().processCycle(
            {i}, [](int id) { return std::format("s{}", id); });
        history().processCycle(
            {}, [](int) { return std::string{}; });
    }

    auto ret = run({"sensor history", "3"});
    std::size_t count = 0;
    std::string::size_type pos = 0;
    while ((pos = ret.find("ID:", pos)) != std::string::npos) { ++count; ++pos; }
    EXPECT_EQ(count, 3u);
}

// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, InvalidParameter)
{
    auto ret = run({"sensor history", "abc"});
    EXPECT_THAT(ret, testing::HasSubstr("Nieprawidłowy parametr"));
}

// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, UnknownSensorDisplayed)
{
    history().processCycle(
        {99}, [](int) { return std::string("Nieznany czujnik"); });

    auto ret = run({"sensor history"});
    EXPECT_THAT(ret, testing::HasSubstr("Nieznany czujnik"));
    EXPECT_THAT(ret, testing::HasSubstr("ID: 99"));
}

// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, ResultsSortedNewestFirst)
{
    addEvent(1, "Pokój1");
    addEvent(2, "Pokój2");
    addEvent(3, "Pokój3");

    auto ret = run({"sensor history"});

    auto pos1 = ret.find("ID: 1)");
    auto pos2 = ret.find("ID: 2)");
    auto pos3 = ret.find("ID: 3)");

    ASSERT_NE(pos1, std::string::npos);
    ASSERT_NE(pos2, std::string::npos);
    ASSERT_NE(pos3, std::string::npos);

    EXPECT_LT(pos3, pos2);
    EXPECT_LT(pos2, pos1);
}

// ---------------------------------------------------------------------------
TEST_F(command_sensor_history_fixture, HelpContainsDescription)
{
    auto h = help();
    EXPECT_THAT(h, testing::HasSubstr("sensor history"));
    EXPECT_THAT(h, testing::HasSubstr("sensor all"));
    EXPECT_THAT(h, testing::HasSubstr("historia"));
}
