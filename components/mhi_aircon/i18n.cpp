// English for every German text of the display. Keep one entry per line:
// tests/check_i18n.py reads this file.
#include "i18n.h"

#include <cstring>

namespace mhi {

namespace {
struct Entry {
  const char *de, *en;
};

const Entry ENTRIES[] = {
    // ---- main page
    {"außen ", "outside "},
    {"NICHT EINGERICHTET", "NOT SET UP"},
    {"VERBINDE …", "CONNECTING …"},
    {"GETRENNT", "DISCONNECTED"},
    {"AUS", "OFF"},
    {"AUTO", "AUTO"},
    {"KÜHLEN", "COOL"},
    {"HEIZEN", "HEAT"},
    {"LÜFTEN", "FAN"},
    {"ENTFEUCHTEN", "DRY"},
    {"LÜFTER", "FAN"},
    {"MENÜ", "MENU"},
    {"Störung ", "Fault "},

    // ---- menu
    {"Einstellungen", "Settings"},
    {"Klimaanlage", "Air conditioner"},
    {"Umschalten", "Switch"},
    {"Ein", "On"},
    {"Aus", "Off"},
    {"Betriebsart", "Mode"},
    {"Auto", "Auto"},
    {"Kühlen", "Cool"},
    {"Heizen", "Heat"},
    {"Lüften", "Fan"},
    {"Entfeuchten", "Dry"},
    {"Ventilator", "Fan speed"},
    {"Stufe ", "Speed "},
    {"Vert. Lamelle", "Vertical vane"},
    {"Hor. Lamelle", "Horiz. vane"},
    {"Schwenken", "Swing"},
    {"Oben", "Top"},
    {"Oben-Mitte", "Upper middle"},
    {"Mitte-Unten", "Lower middle"},
    {"Unten", "Bottom"},
    {"Ganz links", "Far left"},
    {"Links", "Left"},
    {"Halb links", "Left-centre"},
    {"Mitte", "Centre"},
    {"Halb rechts", "Right-centre"},
    {"Rechts", "Right"},
    {"Ganz rechts", "Far right"},
    {"Nicht verbunden", "Not connected"},
    {"Nicht eingerichtet", "Not set up"},
    {"Innen ", "Inside "},
    {" · Außen ", " · Outside "},
    {"Kompressor ", "Compressor "},
    {"taut ab", "defrosting"},
    {"läuft", "running"},
    {"steht", "off"},
    {" · Energie ", " · Energy "},
    {"Keine Störung", "No fault"},
    {"Einrichtung (WLAN, Klimaanlage)", "Setup (Wi-Fi, air conditioner)"},

    // ---- setup
    {"Einrichtung", "Setup"},
    {"WLAN", "Wi-Fi"},
    {"Sprache · Language", "Language · Sprache"},
    {"Du brauchst das WLAN-Passwort. Das Display sucht die Klimaanlage (WLAN-Modul WF-RAC) im WLAN; findet es sie nicht, gibst du ihre IP-Adresse ein.\n\nNeue Angaben gelten erst, wenn die Verbindung damit klappt.",
     "You need the Wi-Fi password. The display looks for the air conditioner (Wi-Fi module WF-RAC) on the network; if it does not find it, enter its IP address.\n\nNew settings only take effect once the connection works with them."},
    {" · nicht verbunden", " · not connected"},
    {"Noch nicht eingerichtet", "Not set up yet"},
    {"Verbunden · ", "Connected · "},
    {"verbinde …", "connecting …"},
    {"Anderes Netz …", "Other network …"},
    {"IP-Adresse eingeben …", "Enter IP address …"},
    {"1 bis 32 Zeichen", "1 to 32 characters"},
    {"Passwort fehlt", "Password missing"},
    {"Mindestens 8 Zeichen", "At least 8 characters"},
    {"Vier Zahlen, z. B. 192.168.1.100", "Four numbers, e.g. 192.168.1.100"},
    {"WLAN verbunden", "Wi-Fi connected"},
    {"Keine Verbindung", "No connection"},
    {"Fertig", "Done"},
    {"Weiter", "Next"},
    {"Klimaanlage verbunden", "Air conditioner connected"},
    {"Name des WLANs (SSID)", "Network name (SSID)"},
    {"Passwort für „", "Password for “"},
    {"“", "”"},
    {"IP-Adresse der Klimaanlage (WLAN-Modul)", "IP address of the air conditioner (Wi-Fi module)"},
    {"In der App: Gerät → Info, oder im Router", "In the app: device → info, or in your router"},
    {"Leer lassen, wenn es offen ist", "Leave empty for an open network"},
    {" Zeichen", " characters"},
    {"Verbinde …", "Connecting …"},
    {"Abbrechen", "Cancel"},
    {"Eingabe ändern", "Change input"},
    {"sehr schwach", "very weak"},
    {"schwach", "weak"},
    {"gut", "good"},
    {"sehr gut", "very good"},
    {"verbunden · ", "connected · "},
    {"Empfang ", "Signal "},
    {" · offen", " · open"},
    {"Suche WLANs …", "Searching for networks …"},
    {"Nur Netze mit 2,4 GHz", "2.4 GHz networks only"},
    {"Modul ", "Module "},
    {" · bisher", " · current"},
    {"Zuerst das WLAN einrichten", "Set up the Wi-Fi first"},
    {"Gefunden – antippen", "Found – tap it"},
    {"Welche Klimaanlage? Die App zeigt das Ende der Nummer.", "Which one? The app shows the end of its number."},
    {"Suche Klimaanlagen im WLAN …", "Searching for air conditioners …"},
    {"Nichts gefunden. Ist sie im selben WLAN?", "Nothing found. Is it on the same network?"},

    // ---- air conditioner (component)
    {"kein WLAN", "no Wi-Fi"},
    {"Nicht übernommen: ", "Not applied: "},
    {"Nicht übernommen", "Not applied"},
    {"keine Antwort", "no answer"},
    {"Gesperrt, gleich neuer Versuch", "Locked, trying again shortly"},
    {"Höchstens 30 °C", "At most 30 °C"},
    {"Mindestens 18 °C", "At least 18 °C"},
    {"ungültige Adresse", "invalid address"},
    {"abgebrochen", "cancelled"},
    {"kein Base64", "not Base64"},
    {"zu kurz", "too short"},
    {"keine gültige Antwort", "no valid answer"},
    {"keine frischen Daten vom Innengerät", "no fresh data from the indoor unit"},
    {"abgelehnt, gerade gesperrt", "refused, locked right now"},
    {"alle vier Anmeldeplätze belegt", "all four account slots taken"},
    {"abgelehnt, nicht angemeldet", "refused, not registered"},
    {"interner Fehler der Klimaanlage", "internal error of the air conditioner"},
    {"anderes Anmeldeformat nötig", "other account format needed"},
    {"keine Bestätigung vom Innengerät", "no confirmation from the indoor unit"},
    {"zu viele Anfragen", "too many requests"},
    {"Antwort ", "answer "},
    {"Warte auf die Uhrzeit", "Waiting for the time"},
    {"Klimaanlage hat jetzt die Adresse ", "Air conditioner now has the address "},
    {"Klimaanlage antwortet über ", "Air conditioner answers over "},
    {"Klimaanlage antwortet nicht: ", "Air conditioner does not answer: "},
    {"Das Gerät ist keine Klimaanlage", "The device is not an air conditioner"},
    {"An dieser Adresse ist eine andere Klimaanlage", "Another air conditioner is at this address"},
    {"Klimaanlage verbunden: ", "Air conditioner connected: "},
    {"Neue Firmware der Klimaanlage: ", "New firmware of the air conditioner: "},
    {"Display bei der Klimaanlage angemeldet (", "Display registered at the air conditioner ("},
    {"Befehl nicht übernommen: ", "Command not applied: "},
    {"Befehl abgelehnt (", "Command refused ("},
    {"), neuer Versuch in ", "), trying again in "},
    {"Gesperrt: gerade von Home Assistant oder der App geschaltet", "Locked: just switched by Home Assistant or the app"},
    {"kein Speicher", "out of memory"},
    {"keine HTTPS-Verbindung", "no HTTPS connection"},
    {"keine Verbindung", "no connection"},
    {"Senden fehlgeschlagen", "sending failed"},
    {"HTTPS gibt es hier nicht", "no HTTPS here"},
    {"kein Socket", "no socket"},
    {"Verbindung abgelehnt", "connection refused"},

    // ---- Wi-Fi (component)
    {"Passwort abgelehnt", "password rejected"},
    {"Netz nicht gefunden (nur 2,4 GHz)", "network not found (2.4 GHz only)"},
};
}  // namespace

const char *tr(const char *de) {
  if (!english() || de == nullptr) return de;
  for (const auto &e : ENTRIES)
    if (strcmp(e.de, de) == 0) return e.en;
  return de;
}

}  // namespace mhi
