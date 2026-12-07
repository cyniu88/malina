#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

#include "../satel_sensor_history.h"

// ---------------------------------------------------------------------------
// Pomocnicze narzędzie: tymczasowy plik na czas testu
// Używa mkdtemp() zamiast /tmp bezpośrednio — bezpieczne uprawnienia (0700)
// ---------------------------------------------------------------------------
class TempFile
{
public:
    TempFile()
    {
        char tmpl[] = "/tmp/satel_sensor_history_XXXXXX";
        char *dir = mkdtemp(tmpl);
        if (dir == nullptr)
            throw std::runtime_error("mkdtemp failed");
        m_dir  = dir;
        m_path = m_dir + "/data.json";
    }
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
protected:
    TempFile tmpFile;

    std::unique_ptr<SatelSensorHistory> makeHistory()
    {
        return std::make_unique<SatelSensorHistory>(tmpFile.path());
    }

    // Uproszczona mapa ID → nazwa
    static std::string nameResolver(int id)
    {
        if (id == 12) return "Salon";
        if (id == 14) return "Kuchnia";
        if (id == 8)  return "Korytarz";
        return "";  // nieznany
    }
};

// ---------------------------------------------------------------------------
// TEST 1: Poprawne zarejestrowanie wywołania czujnika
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
// TEST 2: Poprawne przypisanie nazwy pomieszczenia na podstawie ID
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
// TEST 3: Obsługa nieznanego ID czujnika
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, UnknownSensorId)
{
    auto h = makeHistory();
    h->processCycle({99}, nameResolver);

    auto events = h->getHistory(1);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].sensor_id, 99);
    // nameResolver zwraca "" dla id=99; command_sensor_history zamieni to na
    // "Nieznany czujnik", ale SatelSensorHistory przechowuje to co dostała.
    // Tu testujemy tylko historię — sprawdzamy że sensor_name jest albo puste
    // albo "Nieznany czujnik" (zależy od resolvera przekazanego w processCycle).
    EXPECT_TRUE(events[0].sensor_name.empty() || events[0].sensor_name == "Nieznany czujnik");
}

// ---------------------------------------------------------------------------
// TEST 3b: Nieznane ID z resolverem jak w house_room_handler
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, UnknownSensorIdWithHouseResolver)
{
    auto h = makeHistory();
    // Resolver jak w house_room_handler::endSatelCycle — zwraca "Nieznany czujnik"
    auto houseResolver = [](int /*id*/) -> std::string { return "Nieznany czujnik"; };
    h->processCycle({99}, houseResolver);

    auto events = h->getHistory(1);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].sensor_name, "Nieznany czujnik");
}

// ---------------------------------------------------------------------------
// TEST 4: Poprawne zapisanie daty i godziny
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, TimestampIsSet)
{
    auto h = makeHistory();
    std::time_t before = std::time(nullptr);
    h->processCycle({12}, nameResolver);
    std::time_t after = std::time(nullptr);

    auto events = h->getHistory(1);
    ASSERT_EQ(events.size(), 1u);
    EXPECT_GE(events[0].timestamp, before);
    EXPECT_LE(events[0].timestamp, after);
}

// ---------------------------------------------------------------------------
// TEST 4b: Format daty i godziny
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, DateTimeStringFormat)
{
    SatelSensorEvent ev;
    // Ustaw stały czas: 06.12.2026 08:42:15
    std::tm tm_buf{};
    tm_buf.tm_year = 126;  // 2026 - 1900
    tm_buf.tm_mon  = 11;   // grudzień (0-based)
    tm_buf.tm_mday = 6;
    tm_buf.tm_hour = 8;
    tm_buf.tm_min  = 42;
    tm_buf.tm_sec  = 15;
    tm_buf.tm_isdst = -1;
    ev.timestamp = std::mktime(&tm_buf);
    ev.sensor_id = 12;
    ev.sensor_name = "Salon";

    std::string dt = ev.getDateTimeString();
    EXPECT_THAT(dt, testing::HasSubstr("06.12.2026"));
    EXPECT_THAT(dt, testing::HasSubstr("08:42:15"));
}

// ---------------------------------------------------------------------------
// TEST 5: Odróżnianie wywołań czujników od innych zdarzeń
//         (historia rejestruje tylko to co do niej trafi przez processCycle)
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, OnlyMotionSensorEvents)
{
    auto h = makeHistory();
    // Symulujemy: tylko ID z m_satelIdMap trafia do satelSensorActive,
    // pozostałe idą do event_counters — SatelSensorHistory nie dostaje ich wcale.
    h->processCycle({12, 14}, nameResolver);  // dwa znane czujniki
    // "Inne zdarzenie" w projekcie idzie do myEventHandler, nie tu.
    EXPECT_EQ(h->size(), 2u);
}

// ---------------------------------------------------------------------------
// TEST 6: Zapobieganie duplikowaniu tego samego zdarzenia (zbocze 0→1)
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, NoDuplicateOnSameActiveCycle)
{
    auto h = makeHistory();

    // Cykl 1: czujnik 12 staje się aktywny → rejestrujemy
    h->processCycle({12}, nameResolver);
    EXPECT_EQ(h->size(), 1u);

    // Cykl 2: czujnik 12 nadal aktywny (bit ciągle = 1) → NIE rejestrujemy
    h->processCycle({12}, nameResolver);
    EXPECT_EQ(h->size(), 1u);

    // Cykl 3: czujnik znika (0)
    h->processCycle({}, nameResolver);
    EXPECT_EQ(h->size(), 1u);

    // Cykl 4: czujnik pojawia się ponownie (nowe zdarzenie)
    h->processCycle({12}, nameResolver);
    EXPECT_EQ(h->size(), 2u);
}

// ---------------------------------------------------------------------------
// TEST 7: Trwałość danych — zapis i odczyt z pliku
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, PersistenceAcrossRestart)
{
    // Instancja A — rejestruje zdarzenia i zapisuje
    {
        auto h = makeHistory();
        h->processCycle({12}, nameResolver);
        h->processCycle({}, nameResolver);    // reset
        h->processCycle({14}, nameResolver);
        EXPECT_EQ(h->size(), 2u);
        // processCycle automatycznie zapisuje
    }

    // Instancja B — odczytuje z tego samego pliku
    {
        auto h2 = makeHistory();
        h2->load();
        EXPECT_EQ(h2->size(), 2u);

        auto events = h2->getHistory(10);
        ASSERT_EQ(events.size(), 2u);
        // Pierwszy po posortowaniu od najnowszego
        EXPECT_EQ(events[0].sensor_id, 14);
        EXPECT_EQ(events[1].sensor_id, 12);
    }
}

// ---------------------------------------------------------------------------
// TEST 8: Poprawne sortowanie historii od najnowszego wpisu
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, SortedNewestFirst)
{
    auto h = makeHistory();

    h->processCycle({8}, nameResolver);
    h->processCycle({}, nameResolver);
    h->processCycle({12}, nameResolver);
    h->processCycle({}, nameResolver);
    h->processCycle({14}, nameResolver);

    auto events = h->getHistory(10);
    ASSERT_EQ(events.size(), 3u);

    // Kolejność od najnowszego
    EXPECT_EQ(events[0].sensor_id, 14);
    EXPECT_EQ(events[1].sensor_id, 12);
    EXPECT_EQ(events[2].sensor_id, 8);

    // Znaczniki czasu malejące lub równe (testy mogą działać w tej samej sekundzie)
    EXPECT_GE(events[0].timestamp, events[1].timestamp);
    EXPECT_GE(events[1].timestamp, events[2].timestamp);
}

// ---------------------------------------------------------------------------
// TEST 9: Domyślny limit 20 wpisów
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, DefaultLimitIs20)
{
    auto h = makeHistory();

    // Generujemy 30 unikalnych zdarzeń
    for (int id = 1; id <= 30; ++id)
    {
        h->processCycle({id}, [](int i) -> std::string { return "sensor" + std::to_string(i); });
        h->processCycle({}, [](int) -> std::string { return ""; });  // reset
    }

    EXPECT_EQ(h->size(), 30u);
    auto events = h->getHistory();  // bez argumentu → limit domyślny
    EXPECT_EQ(events.size(), SatelSensorHistory::DEFAULT_LIMIT);
    EXPECT_EQ(events.size(), 20u);
}

// ---------------------------------------------------------------------------
// TEST 10: Poprawny tekst zwracany przez getHistoryText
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
// TEST 11: Pusta historia
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, EmptyHistory)
{
    auto h = makeHistory();
    std::string text = h->getHistoryText();
    EXPECT_STREQ(text.c_str(), "Brak zarejestrowanych wywołań czujników ruchu.");
}

// ---------------------------------------------------------------------------
// TEST 12: Nieznane ID w tekście historii (przez house resolver)
// ---------------------------------------------------------------------------
TEST_F(SatelSensorHistory_fixture, UnknownSensorInHistoryText)
{
    auto h = makeHistory();
    // Symulujemy resolver jak w house_room_handler dla nieznanego ID
    h->processCycle({99}, [](int /*id*/) -> std::string { return "Nieznany czujnik"; });

    std::string text = h->getHistoryText(5);
    EXPECT_THAT(text, testing::HasSubstr("Nieznany czujnik"));
    EXPECT_THAT(text, testing::HasSubstr("ID: 99"));
}
