#pragma once
// Places for sunrise and sunset: country, then the nearest larger city, as with a timezone
// setting. Degrees to two decimals are plenty: 50 km off moves sunrise and sunset by 3-4
// minutes. Country names are German and go through tr(); cities keep their own names.
// A chosen city is stored by its coordinates and a hash of its name, so entries can be
// added or sorted freely.
#include <cstdint>
#include <cstring>
#include <string>

namespace ui::places {

enum Country : uint8_t {
  DE, AT, CH, LI, LU, NL, BE, FR, IT, ES, PT, GB, IE, DK, SE, NO, FI, IS, PL, CZ, SK, HU, SI, HR,
  RS, RO, BG, GR, TR, CY, MT, EE, LV, LT, US, CA, AU, JP, COUNTRY_COUNT
};

// In the order of the enum. The first three come first in the list, the rest sorted by name.
inline const char *const COUNTRIES[] = {
    "Deutschland", "Österreich", "Schweiz", "Liechtenstein", "Luxemburg", "Niederlande", "Belgien",
    "Frankreich", "Italien", "Spanien", "Portugal", "Vereinigtes Königreich", "Irland", "Dänemark",
    "Schweden", "Norwegen", "Finnland", "Island", "Polen", "Tschechien", "Slowakei", "Ungarn",
    "Slowenien", "Kroatien", "Serbien", "Rumänien", "Bulgarien", "Griechenland", "Türkei", "Zypern",
    "Malta", "Estland", "Lettland", "Litauen", "USA", "Kanada", "Australien", "Japan",
};
static_assert(sizeof(COUNTRIES) / sizeof(COUNTRIES[0]) == COUNTRY_COUNT, "one name per country");
constexpr int PINNED = 3;  // Deutschland, Österreich, Schweiz on top

struct City {
  Country country;
  const char *name;
  float lat, lon;    // degrees, north and east positive
  const char *tz;    // set for the city a timezone stands for ("" otherwise)
};

inline const City CITIES[] = {
    // ---- Deutschland
    {DE, "Aachen", 50.78f, 6.08f, ""},
    {DE, "Augsburg", 48.37f, 10.90f, ""},
    {DE, "Berlin", 52.52f, 13.40f, "Europe/Berlin"},
    {DE, "Bielefeld", 52.02f, 8.53f, ""},
    {DE, "Bochum", 51.48f, 7.22f, ""},
    {DE, "Bonn", 50.74f, 7.10f, ""},
    {DE, "Braunschweig", 52.27f, 10.52f, ""},
    {DE, "Bremen", 53.08f, 8.80f, ""},
    {DE, "Chemnitz", 50.83f, 12.92f, ""},
    {DE, "Cottbus", 51.76f, 14.33f, ""},
    {DE, "Dortmund", 51.51f, 7.47f, ""},
    {DE, "Dresden", 51.05f, 13.74f, ""},
    {DE, "Duisburg", 51.43f, 6.76f, ""},
    {DE, "Düsseldorf", 51.23f, 6.77f, ""},
    {DE, "Erfurt", 50.98f, 11.03f, ""},
    {DE, "Essen", 51.46f, 7.01f, ""},
    {DE, "Flensburg", 54.78f, 9.44f, ""},
    {DE, "Frankfurt am Main", 50.11f, 8.68f, ""},
    {DE, "Freiburg im Breisgau", 47.99f, 7.85f, ""},
    {DE, "Görlitz", 51.15f, 14.99f, ""},
    {DE, "Göttingen", 51.54f, 9.93f, ""},
    {DE, "Halle (Saale)", 51.48f, 11.97f, ""},
    {DE, "Hamburg", 53.55f, 9.99f, ""},
    {DE, "Hannover", 52.37f, 9.73f, ""},
    {DE, "Heidelberg", 49.40f, 8.67f, ""},
    {DE, "Ingolstadt", 48.77f, 11.42f, ""},
    {DE, "Jena", 50.93f, 11.59f, ""},
    {DE, "Karlsruhe", 49.01f, 8.40f, ""},
    {DE, "Kassel", 51.31f, 9.48f, ""},
    {DE, "Kiel", 54.32f, 10.13f, ""},
    {DE, "Koblenz", 50.36f, 7.59f, ""},
    {DE, "Köln", 50.94f, 6.96f, ""},
    {DE, "Konstanz", 47.66f, 9.18f, ""},
    {DE, "Leipzig", 51.34f, 12.37f, ""},
    {DE, "Lübeck", 53.87f, 10.69f, ""},
    {DE, "Magdeburg", 52.13f, 11.63f, ""},
    {DE, "Mainz", 50.00f, 8.27f, ""},
    {DE, "Mannheim", 49.49f, 8.47f, ""},
    {DE, "München", 48.14f, 11.58f, ""},
    {DE, "Münster", 51.96f, 7.63f, ""},
    {DE, "Nürnberg", 49.45f, 11.08f, ""},
    {DE, "Oldenburg", 53.14f, 8.21f, ""},
    {DE, "Osnabrück", 52.28f, 8.05f, ""},
    {DE, "Passau", 48.57f, 13.43f, ""},
    {DE, "Potsdam", 52.40f, 13.07f, ""},
    {DE, "Regensburg", 49.01f, 12.10f, ""},
    {DE, "Rostock", 54.09f, 12.10f, ""},
    {DE, "Saarbrücken", 49.24f, 6.99f, ""},
    {DE, "Schwerin", 53.63f, 11.41f, ""},
    {DE, "Stuttgart", 48.78f, 9.18f, ""},
    {DE, "Trier", 49.75f, 6.64f, ""},
    {DE, "Ulm", 48.40f, 9.99f, ""},
    {DE, "Wiesbaden", 50.08f, 8.24f, ""},
    {DE, "Wuppertal", 51.26f, 7.15f, ""},
    {DE, "Würzburg", 49.79f, 9.95f, ""},
    // ---- Österreich
    {AT, "Bregenz", 47.50f, 9.75f, ""},
    {AT, "Eisenstadt", 47.85f, 16.52f, ""},
    {AT, "Graz", 47.07f, 15.44f, ""},
    {AT, "Innsbruck", 47.27f, 11.40f, ""},
    {AT, "Klagenfurt", 46.62f, 14.31f, ""},
    {AT, "Linz", 48.31f, 14.29f, ""},
    {AT, "Salzburg", 47.81f, 13.04f, ""},
    {AT, "St. Pölten", 48.20f, 15.63f, ""},
    {AT, "Villach", 46.61f, 13.85f, ""},
    {AT, "Wien", 48.21f, 16.37f, "Europe/Vienna"},
    // ---- Schweiz
    {CH, "Basel", 47.56f, 7.59f, ""},
    {CH, "Bern", 46.95f, 7.45f, ""},
    {CH, "Chur", 46.85f, 9.53f, ""},
    {CH, "Genève", 46.20f, 6.14f, ""},
    {CH, "Lausanne", 46.52f, 6.63f, ""},
    {CH, "Lugano", 46.00f, 8.95f, ""},
    {CH, "Luzern", 47.05f, 8.31f, ""},
    {CH, "Sion", 46.23f, 7.36f, ""},
    {CH, "St. Gallen", 47.42f, 9.37f, ""},
    {CH, "Zürich", 47.38f, 8.54f, "Europe/Zurich"},
    // ---- rest of Europe
    {LI, "Vaduz", 47.14f, 9.52f, "Europe/Vaduz"},
    {LU, "Luxembourg", 49.61f, 6.13f, "Europe/Luxembourg"},
    {NL, "Amsterdam", 52.37f, 4.90f, "Europe/Amsterdam"},
    {NL, "Den Haag", 52.08f, 4.30f, ""},
    {NL, "Eindhoven", 51.44f, 5.47f, ""},
    {NL, "Groningen", 53.22f, 6.57f, ""},
    {NL, "Rotterdam", 51.92f, 4.48f, ""},
    {NL, "Utrecht", 52.09f, 5.12f, ""},
    {BE, "Antwerpen", 51.22f, 4.40f, ""},
    {BE, "Bruxelles", 50.85f, 4.35f, "Europe/Brussels"},
    {BE, "Gent", 51.05f, 3.72f, ""},
    {BE, "Liège", 50.63f, 5.57f, ""},
    {FR, "Bordeaux", 44.84f, -0.58f, ""},
    {FR, "Lille", 50.63f, 3.06f, ""},
    {FR, "Lyon", 45.76f, 4.84f, ""},
    {FR, "Marseille", 43.30f, 5.37f, ""},
    {FR, "Nantes", 47.22f, -1.55f, ""},
    {FR, "Nice", 43.70f, 7.27f, ""},
    {FR, "Paris", 48.86f, 2.35f, "Europe/Paris"},
    {FR, "Rennes", 48.11f, -1.68f, ""},
    {FR, "Strasbourg", 48.57f, 7.75f, ""},
    {FR, "Toulouse", 43.60f, 1.44f, ""},
    {IT, "Bari", 41.12f, 16.87f, ""},
    {IT, "Bologna", 44.49f, 11.34f, ""},
    {IT, "Bolzano", 46.50f, 11.35f, ""},
    {IT, "Firenze", 43.77f, 11.26f, ""},
    {IT, "Milano", 45.46f, 9.19f, ""},
    {IT, "Napoli", 40.85f, 14.27f, ""},
    {IT, "Palermo", 38.12f, 13.36f, ""},
    {IT, "Roma", 41.90f, 12.50f, "Europe/Rome"},
    {IT, "Torino", 45.07f, 7.69f, ""},
    {IT, "Venezia", 45.44f, 12.32f, ""},
    {ES, "Barcelona", 41.39f, 2.17f, ""},
    {ES, "Bilbao", 43.26f, -2.93f, ""},
    {ES, "Las Palmas de Gran Canaria", 28.12f, -15.43f, "Atlantic/Canary"},
    {ES, "Madrid", 40.42f, -3.70f, "Europe/Madrid"},
    {ES, "Málaga", 36.72f, -4.42f, ""},
    {ES, "Palma", 39.57f, 2.65f, ""},
    {ES, "Santa Cruz de Tenerife", 28.46f, -16.25f, ""},
    {ES, "Sevilla", 37.39f, -5.98f, ""},
    {ES, "Valencia", 39.47f, -0.38f, ""},
    {PT, "Faro", 37.02f, -7.93f, ""},
    {PT, "Funchal", 32.65f, -16.91f, "Atlantic/Madeira"},
    {PT, "Lisboa", 38.72f, -9.14f, "Europe/Lisbon"},
    {PT, "Porto", 41.15f, -8.61f, ""},
    {GB, "Belfast", 54.60f, -5.93f, ""},
    {GB, "Birmingham", 52.49f, -1.89f, ""},
    {GB, "Cardiff", 51.48f, -3.18f, ""},
    {GB, "Edinburgh", 55.95f, -3.19f, ""},
    {GB, "Glasgow", 55.86f, -4.25f, ""},
    {GB, "London", 51.51f, -0.13f, "Europe/London"},
    {GB, "Manchester", 53.48f, -2.24f, ""},
    {IE, "Cork", 51.90f, -8.47f, ""},
    {IE, "Dublin", 53.35f, -6.26f, "Europe/Dublin"},
    {DK, "Aarhus", 56.16f, 10.20f, ""},
    {DK, "København", 55.68f, 12.57f, "Europe/Copenhagen"},
    {SE, "Göteborg", 57.71f, 11.97f, ""},
    {SE, "Malmö", 55.60f, 13.00f, ""},
    {SE, "Stockholm", 59.33f, 18.07f, "Europe/Stockholm"},
    {NO, "Bergen", 60.39f, 5.32f, ""},
    {NO, "Oslo", 59.91f, 10.75f, "Europe/Oslo"},
    {NO, "Tromsø", 69.65f, 18.96f, ""},
    {FI, "Helsinki", 60.17f, 24.94f, "Europe/Helsinki"},
    {IS, "Reykjavík", 64.15f, -21.94f, "Atlantic/Reykjavik"},
    {PL, "Gdańsk", 54.35f, 18.65f, ""},
    {PL, "Kraków", 50.06f, 19.94f, ""},
    {PL, "Poznań", 52.41f, 16.93f, ""},
    {PL, "Szczecin", 53.43f, 14.55f, ""},
    {PL, "Warszawa", 52.23f, 21.01f, "Europe/Warsaw"},
    {PL, "Wrocław", 51.11f, 17.03f, ""},
    {CZ, "Brno", 49.20f, 16.61f, ""},
    {CZ, "Praha", 50.08f, 14.44f, "Europe/Prague"},
    {SK, "Bratislava", 48.15f, 17.11f, "Europe/Bratislava"},
    {HU, "Budapest", 47.50f, 19.04f, "Europe/Budapest"},
    {SI, "Ljubljana", 46.06f, 14.51f, "Europe/Ljubljana"},
    {HR, "Split", 43.51f, 16.44f, ""},
    {HR, "Zagreb", 45.81f, 15.98f, "Europe/Zagreb"},
    {RS, "Beograd", 44.79f, 20.45f, "Europe/Belgrade"},
    {RO, "București", 44.43f, 26.10f, "Europe/Bucharest"},
    {BG, "Sofia", 42.70f, 23.32f, "Europe/Sofia"},
    {GR, "Athína", 37.98f, 23.73f, "Europe/Athens"},
    {GR, "Thessaloníki", 40.64f, 22.94f, ""},
    {TR, "Antalya", 36.90f, 30.70f, ""},
    {TR, "İstanbul", 41.01f, 28.98f, "Europe/Istanbul"},
    {CY, "Nicosia", 35.17f, 33.36f, "Asia/Nicosia"},
    {MT, "Valletta", 35.90f, 14.51f, "Europe/Malta"},
    {EE, "Tallinn", 59.44f, 24.75f, "Europe/Tallinn"},
    {LV, "Riga", 56.95f, 24.11f, "Europe/Riga"},
    {LT, "Vilnius", 54.69f, 25.28f, "Europe/Vilnius"},
    // ---- elsewhere
    {US, "Chicago", 41.88f, -87.63f, "America/Chicago"},
    {US, "Denver", 39.74f, -104.99f, "America/Denver"},
    {US, "Houston", 29.76f, -95.37f, ""},
    {US, "Los Angeles", 34.05f, -118.24f, "America/Los_Angeles"},
    {US, "Miami", 25.76f, -80.19f, ""},
    {US, "New York", 40.71f, -74.01f, "America/New_York"},
    {US, "San Francisco", 37.77f, -122.42f, ""},
    {US, "Seattle", 47.61f, -122.33f, ""},
    {CA, "Montréal", 45.50f, -73.57f, ""},
    {CA, "Toronto", 43.65f, -79.38f, "America/Toronto"},
    {CA, "Vancouver", 49.28f, -123.12f, "America/Vancouver"},
    {AU, "Melbourne", -37.81f, 144.96f, "Australia/Melbourne"},
    {AU, "Sydney", -33.87f, 151.21f, "Australia/Sydney"},
    {JP, "Tokyo", 35.68f, 139.69f, "Asia/Tokyo"},
};
constexpr int CITY_COUNT = sizeof(CITIES) / sizeof(CITIES[0]);

/// FNV-1a of the name: how a chosen city is stored
inline uint32_t hash(const char *s) {
  uint32_t h = 2166136261u;
  for (; *s; s++) h = (h ^ (uint8_t) *s) * 16777619u;
  return h;
}
/// The city stored under `h`, or nullptr
inline const City *by_hash(uint32_t h) {
  for (const auto &c : CITIES)
    if (hash(c.name) == h) return &c;
  return nullptr;
}
/// The city a timezone such as "Europe/Berlin" stands for, or nullptr
inline const City *for_timezone(const std::string &tz) {
  for (const auto &c : CITIES)
    if (*c.tz && tz == c.tz) return &c;
  return nullptr;
}

}  // namespace ui::places
