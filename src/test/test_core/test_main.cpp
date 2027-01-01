// pio test -e sim
#include <LovyanGFX.hpp>
#include <unity.h>

#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "app/Geo.h"
#include "app/LabelLayout.h"
#include "app/OpenSkyClient.h"
#include "app/RadarApp.h"
#include "app/StatesParser.h"
#include "app/TrackedAircraft.h"
#include "app/Units.h"

void setUp() {}
void tearDown() {}

// ---- geometry and units ----

static void ProjectionKeepsShape()
{
    // At 60N a degree of longitude is half a degree of latitude on the ground.
    auto north = Geo::Project(61, 10, 60, 10, 1.0, 100);
    auto east = Geo::Project(60, 12, 60, 10, 1.0, 100);
    TEST_ASSERT_FLOAT_WITHIN(0.01, 0, north.first);
    TEST_ASSERT_FLOAT_WITHIN(0.01, -100, north.second);
    TEST_ASSERT_FLOAT_WITHIN(0.01, 100, east.first);
}

static void BearingAndDistance()
{
    TEST_ASSERT_EQUAL(0, Geo::BearingFrom(27, -82, 28, -82).degrees);
    TEST_ASSERT_EQUAL(90, Geo::BearingFrom(27, -82, 27, -81).degrees);
    TEST_ASSERT_EQUAL(270, Geo::BearingFrom(27, -82, 27, -83).degrees);
    TEST_ASSERT_FLOAT_WITHIN(0.01, 60, Geo::BearingFrom(27, -82, 28, -82).nauticalMiles);
}

static void ConvertsUnits()
{
    TEST_ASSERT_EQUAL(10000, Units::Feet(3048));
    TEST_ASSERT_EQUAL(100, Units::Knots(51.4444f));
    TEST_ASSERT_EQUAL(1000, Units::FeetPerMinute(5.08f));
}

static void CreditsFollowPriceList()
{
    TEST_ASSERT_EQUAL(1, Geo::CreditCost({ 0, 5, 0, 5 }));
    TEST_ASSERT_EQUAL(2, Geo::CreditCost({ 0, 10, 0, 10 }));
    TEST_ASSERT_EQUAL(3, Geo::CreditCost({ 0, 20, 0, 20 }));
    TEST_ASSERT_EQUAL(4, Geo::CreditCost({ 0, 21, 0, 20 }));
}

static void IntervalFitsDailyAllowance()
{
    RadarConfig c;
    TEST_ASSERT_LESS_OR_EQUAL(400, 86400000u / OpenSkyClient::FetchIntervalMs(c));
    c.clientId = c.clientSecret = "x";
    TEST_ASSERT_LESS_OR_EQUAL(4000, 86400000u / OpenSkyClient::FetchIntervalMs(c));
}

// ---- parser ----

static const std::string STATES = R"({"time":1,"states":[
  ["abc",null,"A \"]\\",5,6,-1.5,51.5,null,false,100,90,null,[1,2],3048,null,false,0],
  ["def","NOPOS","X",null,6,null,null,null,false,null,null,null,null,null,null,false,0],
  ["fed","GROUND","X",5,6,1,2,null,true,1,1,null,null,null,null,false,0],
  ["123","DAL1   ","X",5,6,1,2,30,false,1,1,null,null,null,"1200",false,0]]})";

static void ParsesInPiecesOfAnySize()
{
    for (size_t piece : { size_t(1), size_t(7), STATES.size() }) {
        StatesParser p;
        for (size_t i = 0; i < STATES.size(); i += piece)
            p.Feed(STATES.data() + i, std::min(piece, STATES.size() - i));
        TEST_ASSERT_TRUE(p.Complete());
        TEST_ASSERT_EQUAL(2, p.aircraft.size());
        TEST_ASSERT_EQUAL_STRING("abc", p.aircraft[0].Name().c_str()); // no callsign
        TEST_ASSERT_EQUAL_STRING("A \"]\\", p.aircraft[0].country.c_str());
        TEST_ASSERT_EQUAL_FLOAT(3048, p.aircraft[0].altitude); // geometric as a fallback
        TEST_ASSERT_EQUAL_STRING("DAL1", p.aircraft[1].callsign.c_str());
    }
}

static bool Completes(const std::string& text)
{
    StatesParser p;
    p.Feed(text.data(), text.size());
    return p.Complete();
}

static void RejectsBrokenReplies()
{
    TEST_ASSERT_TRUE(Completes(R"({"time":1,"states":null})"));
    TEST_ASSERT_FALSE(Completes("<html>{}</html>"));
    TEST_ASSERT_FALSE(Completes(""));
    TEST_ASSERT_FALSE(Completes(STATES.substr(0, STATES.size() / 2)));
}

// ---- motion ----

static Aircraft Eastbound()
{
    Aircraft a;
    a.velocity = 111.32f; // 0.001 degrees per second
    a.trueTrack = 90;
    return a;
}

static void DeadReckonsAlongTrack()
{
    TrackedAircraft t(Eastbound(), 1000);
    auto p = t.DisplayPosition(11000);
    TEST_ASSERT_FLOAT_WITHIN(1e-5, 0, p.first);
    TEST_ASSERT_FLOAT_WITHIN(1e-5, 0.01, p.second);
}

static void UpdateDoesNotJump()
{
    TrackedAircraft t(Eastbound(), 0);
    Aircraft next = Eastbound();
    next.latitude = 0.5;
    const auto before = t.DisplayPosition(10000);
    t.Update(next, 10000);
    TEST_ASSERT_FLOAT_WITHIN(1e-6, before.first, t.DisplayPosition(10000).first);
    TEST_ASSERT_FLOAT_WITHIN(1e-6, 0.5, t.DisplayPosition(20000).first);
}

// ---- labels ----

static void LabelsNeverOverlap()
{
    std::vector<Label> labels(60);
    std::vector<LabelItem> items;
    for (int i = 0; i < 60; i++) items.push_back({ (i * 73) % 240, (i * 41) % 240, &labels[i] });
    LabelLayout::Arrange(items, 240);

    std::vector<Rect> placed;
    for (auto& item : items) {
        if (item.label->lines == 0) continue;
        const Rect r = LabelLayout::Bounds(item.x, item.y, *item.label);
        TEST_ASSERT_TRUE(r.x >= 0 && r.y >= 0 && r.x + r.w <= 240 && r.y + r.h <= 240);
        for (const Rect& other : placed) TEST_ASSERT_FALSE(r.Overlaps(other));
        placed.push_back(r);
    }
    TEST_ASSERT_GREATER_THAN(10, placed.size());
}

static void EarlierAircraftGetFirstChoice()
{
    Label first, second;
    std::vector<LabelItem> items{ { 120, 120, &first }, { 124, 140, &second } };
    std::swap(items[0].y, items[1].y); // the second would want the space the first takes
    LabelLayout::Arrange(items, 240);
    TEST_ASSERT_EQUAL(0, first.slot);
    TEST_ASSERT_EQUAL(3, first.lines);
    TEST_ASSERT_NOT_EQUAL(0, second.slot);
    TEST_ASSERT_EQUAL(3, second.lines);
}

static void LabelsStayPut()
{
    Label label;
    label.slot = 4;
    std::vector<LabelItem> items{ { 120, 120, &label } };
    LabelLayout::Arrange(items, 240);
    TEST_ASSERT_EQUAL(4, label.slot);
}

// ---- the whole app, with a fake network ----

class FakeHttp : public HttpClient {
public:
    std::mutex mutex;
    std::vector<std::string> urls;
    int status = 200;
    long retryAfter = 0;

    HttpResponse Get(const std::string& url, const HttpHeaders&, const BodySink& onBody) override
    {
        std::lock_guard<std::mutex> lock(mutex);
        urls.push_back(url);
        const std::string body =
            R"({"time":1,"states":[["abc","DAL1","US",5,5,-82.5544,27.3946,1000,false,0,0,0,null,null,null,false,0]]})";
        onBody(body.data(), body.size());
        HttpResponse r;
        r.status = status;
        r.retryAfterSeconds = retryAfter;
        return r;
    }
    HttpResponse Post(const std::string&, const std::string&, const HttpHeaders&) override { return {}; }
};

class FakeSettings : public Settings {
public:
    std::map<std::string, std::string> values;
    std::string Get(const char* key) override { return values[key]; }
    void Set(const char* key, const std::string& value) override { values[key] = value; }
};

struct AppRig {
    lgfx::LGFX_Sprite canvas;
    FakeHttp http;
    FakeSettings settings;
    RadarApp app{ canvas, http, settings };
    uint32_t now = 0;

    AppRig()
    {
        canvas.setColorDepth(16);
        canvas.createSprite(240, 320);
        app.Begin();
        Step(0);
    }
    void Step(uint32_t ms)
    {
        now += ms;
        app.Frame(now);
        app.WaitForFetch();
        app.Frame(now);
    }
    void Tap(int x, int y)
    {
        for (int i = 0; i < 3; i++) app.Frame(now += 33, { true, x, y });
        for (int i = 0; i < 2; i++) app.Frame(now += 33);
        app.WaitForFetch();
        app.Frame(now);
    }
};

static void StartsAtFirstAirport()
{
    AppRig rig;
    TEST_ASSERT_EQUAL(1, rig.http.urls.size());
    TEST_ASSERT_TRUE(rig.http.urls[0].find("lamin=27.0613") != std::string::npos); // SRQ less 20 nm
}

static void PickingAnAirportFetchesIt()
{
    AppRig rig;
    rig.Tap(30, 15);  // airport button
    rig.Tap(100, 90); // second row: TPA
    TEST_ASSERT_EQUAL_STRING("TPA", rig.settings.values["airport"].c_str());
    TEST_ASSERT_EQUAL(2, rig.http.urls.size());
    TEST_ASSERT_TRUE(rig.http.urls[1].find("lamin=27.6422") != std::string::npos);
}

static void OnlyZoomingOutFetches()
{
    AppRig rig;
    rig.Tap(85, 15); // in, to 10 nm
    rig.Step(2000);
    TEST_ASSERT_EQUAL_STRING("10", rig.settings.values["range-nm"].c_str());
    TEST_ASSERT_EQUAL(1, rig.http.urls.size());
    rig.Tap(175, 15); // back to 20
    rig.Tap(175, 15); // 40
    rig.Tap(175, 15); // 80
    rig.Step(2000);
    TEST_ASSERT_EQUAL_STRING("80", rig.settings.values["range-nm"].c_str());
    TEST_ASSERT_EQUAL(2, rig.http.urls.size()); // one request for three taps
}

static void RateLimitIsObeyed()
{
    AppRig rig;
    rig.http.status = 429;
    rig.http.retryAfter = 3600;
    rig.Tap(30, 15);
    rig.Tap(100, 90);
    TEST_ASSERT_EQUAL(2, rig.http.urls.size());
    rig.Tap(30, 15);
    rig.Tap(100, 130); // another airport
    rig.Step(3000 * 1000);
    TEST_ASSERT_EQUAL(2, rig.http.urls.size());
    rig.Step(700 * 1000);
    TEST_ASSERT_EQUAL(3, rig.http.urls.size());
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(ProjectionKeepsShape);
    RUN_TEST(BearingAndDistance);
    RUN_TEST(ConvertsUnits);
    RUN_TEST(CreditsFollowPriceList);
    RUN_TEST(IntervalFitsDailyAllowance);
    RUN_TEST(ParsesInPiecesOfAnySize);
    RUN_TEST(RejectsBrokenReplies);
    RUN_TEST(DeadReckonsAlongTrack);
    RUN_TEST(UpdateDoesNotJump);
    RUN_TEST(LabelsNeverOverlap);
    RUN_TEST(EarlierAircraftGetFirstChoice);
    RUN_TEST(LabelsStayPut);
    RUN_TEST(StartsAtFirstAirport);
    RUN_TEST(PickingAnAirportFetchesIt);
    RUN_TEST(OnlyZoomingOutFetches);
    RUN_TEST(RateLimitIsObeyed);
    return UNITY_END();
}
