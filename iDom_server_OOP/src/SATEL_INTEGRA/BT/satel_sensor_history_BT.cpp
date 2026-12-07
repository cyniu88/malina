#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <array>
#include <chrono>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

#include "../satel_sensor_history.h"

// ---------------------------------------------------------------------------
// Dedykowany wyjątek dla błędów infrastruktury testowej
// ---------------------------------------------------------------------------
struct TempDirError : std::runtime_error
{
    using std::runtime_error::runtime_error;
};

// ---------------------------------------------------------------------------
// Pomocnicze narzędzie: tymczasowy katalog + plik na czas testu
// mkdtemp() tworzy katalog z uprawnieniami 0700 — bezpieczne
// ---------------------------------------------------------------------------
class TempFile
{
public:
    TempFile()
    {
        const auto base = std::filesystem::temp_directory_path() / "satel_hist_XXXXXX";
        std::array<char, 64> tmpl{};
        const std::string s = base.string();
        std::copy(s.begin(), s.end(), tmpl.begin());

        const char *dir = mkdtemp(tmpl.data());
        if (dir == nullptr)
            throw TempDirError("mkdtemp failed");
        m_dir  = dir;
        m_path = m_dir + "/data.json";
    }

    TempFile(const TempFile &)            = delete;
    TempFile &operator=(const TempFile &) = delete;
    TempFile(TempFile &&)                 = default;
    TempFile &operator=(TempFile &&)      = default;

    ~TempFile()
    {
        std::filesystem::remove(m_path);
        std::filesystem::remove(m_dir);
    }

    const std::string &path() const { return m_path; }

private:
    std::string m_dir;
    std::string m_path;
};

// ---------------------------------------------------------------------------
// Fixture
// ---------------------------------------------------------------------------
class SatelSensorHistory_fixture : public ::testing::Test
{
private:
    TempFile tmpFile;

protected:
    std::unique_ptr<SatelSensorHistory> makeHistory()
    {
        return std::make_unique<SatelSensorHistory>(tmpFile.path());
    }

    static std::string nameResolver(int id)
    {
        if (id == 12) return "Salon";
        if (id == 14) return "Kuchnia";
        if (id == 8)  return "Korytarz";
        return "";
    }
};

// ---------------------------------------------------------------------------
// TEST 1
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, RegisterOneSensorEvent)
{
    auto h = makeHistory();
    h->processCycle({12}, nameResolver);

    EXPECT_EQ(h->size(), 1u);
    auto events = h->getHistory(10);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].sensor_id, 12);
}

// ---------------------------------------------------------------------------
// TEST 2
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, SensorNameFromId)
{
    auto h = makeHistory();
    h->processCycle({12}, nameResolver);

    auto events = h->getHistory(1);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].sensor_name, "Salon");
}

// ---------------------------------------------------------------------------
// TEST 3
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, UnknownSensorId)
{
    auto h = makeHistory();
    h->processCycle({99}, nameResolver);

    auto events = h->getHistory(1);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].sensor_id, 99);
    EXPECT_TRUE(events[0].sensor_name.empty() ||
                events[0].sensor_name == "Nieznany czujnik");
}

// ---------------------------------------------------------------------------
// TEST 3b
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, UnknownSensorIdWithHouseResolver)
{
    auto h = makeHistory();
    h->processCycle({99}, [](int) { return std::string("Nieznany czujnik"); });

    auto events = h->getHistory(1);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].sensor_name, "Nieznany czujnik");
}

// ---------------------------------------------------------------------------
// TEST 4
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, TimestampIsSet)
{
    auto h = makeHistory();
    const auto before = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::now());
    h->processCycle({12}, nameResolver);
    const auto after = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::now());

    auto events = h->getHistory(1);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_GE(events[0].timestamp, before);
    EXPECT_LE(events[0].timestamp, after);
}

// ---------------------------------------------------------------------------
// TEST 4b
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, DateTimeStringFormat)
{
    SatelSensorEvent ev;
    std::tm tm_buf{};
    tm_buf.tm_year  = 126;
    tm_buf.tm_mon   = 11;
    tm_buf.tm_mday  = 6;
    tm_buf.tm_hour  = 8;
    tm_buf.tm_min   = 42;
    tm_buf.tm_sec   = 15;
    tm_buf.tm_isdst = -1;
    ev.timestamp    = std::mktime(&tm_buf);
    ev.sensor_id    = 12;
    ev.sensor_name  = "Salon";

    std::string dt = ev.getDateTimeString();
    EXPECT_THAT(dt, testing::HasSubstr("06.12.2026"));
    EXPECT_THAT(dt, testing::HasSubstr("08:42:15"));
}

// ---------------------------------------------------------------------------
// TEST 5
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, OnlyMotionSensorEvents)
{
    auto h = makeHistory();
    h->processCycle({12, 14}, nameResolver);
    EXPECT_EQ(h->size(), 2u);
}

// ---------------------------------------------------------------------------
// TEST 6
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, NoDuplicateOnSameActiveCycle)
{
    auto h = makeHistory();

    h->processCycle({12}, nameResolver);
    EXPECT_EQ(h->size(), 1u);

    h->processCycle({12}, nameResolver);
    EXPECT_EQ(h->size(), 1u);

    h->processCycle({}, nameResolver);
    EXPECT_EQ(h->size(), 1u);

    h->processCycle({12}, nameResolver);
    EXPECT_EQ(h->size(), 2u);
}

// ---------------------------------------------------------------------------
// TEST 7
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, PersistenceAcrossRestart)
{
    {
        auto h = makeHistory();
        h->processCycle({12}, nameResolver);
        h->processCycle({}, nameResolver);
        h->processCycle({14}, nameResolver);
        EXPECT_EQ(h->size(), 2u);
    }
    {
        auto h2 = makeHistory();
        h2->load();
        EXPECT_EQ(h2->size(), 2u);

        auto events = h2->getHistory(10);
        ASSERT_EQ(events.size(), 2u);
        EXPECT_EQ(events[0].sensor_id, 14);
        EXPECT_EQ(events[1].sensor_id, 12);
    }
}

// ---------------------------------------------------------------------------
// TEST 8
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, SortedNewestFirst)
{
    auto h = makeHistory();

    h->processCycle({8},  nameResolver);
    h->processCycle({},   nameResolver);
    h->processCycle({12}, nameResolver);
    h->processCycle({},   nameResolver);
    h->processCycle({14}, nameResolver);

    auto events = h->getHistory(10);
    ASSERT_EQ(events.size(), 3u);

    EXPECT_EQ(events[0].sensor_id, 14);
    EXPECT_EQ(events[1].sensor_id, 12);
    EXPECT_EQ(events[2].sensor_id, 8);

    EXPECT_GE(events[0].timestamp, events[1].timestamp);
    EXPECT_GE(events[1].timestamp, events[2].timestamp);
}

// ---------------------------------------------------------------------------
// TEST 9
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, DefaultLimitIs20)
{
    auto h = makeHistory();

    for (int id = 1; id <= 30; ++id)
    {
        h->processCycle({id}, [](int i) { return "sensor" + std::to_string(i); });
        h->processCycle({},   [](int)   { return std::string{}; });
    }

    EXPECT_EQ(h->size(), 30u);
    auto events = h->getHistory();
    EXPECT_EQ(events.size(), SatelSensorHistory::DEFAULT_LIMIT);
    EXPECT_EQ(events.size(), 20u);
}

// ---------------------------------------------------------------------------
// TEST 10
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, HistoryTextFormat)
{
    auto h = makeHistory();
    h->processCycle({12}, nameResolver);

    std::string text = h->getHistoryText(20);

    EXPECT_THAT(text, testing::HasSubstr("Historia wywołań czujników ruchu"));
    EXPECT_THAT(text, testing::HasSubstr("Salon"));
    EXPECT_THAT(text, testing::HasSubstr("ID: 12"));
}

// ---------------------------------------------------------------------------
// TEST 11
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, EmptyHistory)
{
    auto h = makeHistory();
    std::string text = h->getHistoryText();
    EXPECT_STREQ(text.c_str(), "Brak zarejestrowanych wywołań czujników ruchu.");
}

// ---------------------------------------------------------------------------
// TEST 12
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, UnknownSensorInHistoryText)
{
    auto h = makeHistory();
    h->processCycle({99}, [](int) { return std::string("Nieznany czujnik"); });

    std::string text = h->getHistoryText(5);
    EXPECT_THAT(text, testing::HasSubstr("Nieznany czujnik"));
    EXPECT_THAT(text, testing::HasSubstr("ID: 99"));
}
