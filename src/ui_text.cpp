#include "ui_text.h"
#include <string.h>

namespace {
constexpr UiText kSwedish = {
    {"MYCKET LÅGT", "LÅGT", "NORMALT", "HÖGT", "MYCKET HÖGT"},
    "Billigaste",
    "h",
    "nu",
    "idag",
    "imorgon",
    "Aktuellt pris saknas",
    "Inget Wi-Fi",
    "Starta om enheten för att ställa in Wi-Fi",
    "Hämtningen misslyckades",
    "Inga priser",
    "Klockan är inte ställd",
    "Ingen data från Nord Pool",
    "Ogiltiga prisdata",
    "Ansluter till Wi-Fi",
    "Hämtar priser",
    "Wi-Fi-inställning",
    "1) Skanna koden eller anslut:",
    "Lösenord:",
    "2) Öppna",
    "3) Välj inställningar och spara",
    "Tidsgräns:",
    '/',
    false,
};

constexpr UiText kNorwegian = {
    {"SVÆRT LAV", "LAV", "NORMAL", "HØY", "SVÆRT HØY"},
    "Billigste",
    "t",
    "nå",
    "i dag",
    "i morgen",
    "Mangler nåværende pris",
    "Ingen Wi-Fi",
    "Start enheten på nytt for å sette opp Wi-Fi",
    "Henting mislyktes",
    "Ingen priser",
    "Klokken er ikke stilt",
    "Ingen data fra Nord Pool",
    "Ugyldige prisdata",
    "Kobler til Wi-Fi",
    "Henter priser",
    "Wi-Fi-oppsett",
    "1) Skann koden eller koble til:",
    "Passord:",
    "2) Åpne",
    "3) Velg innstillinger og lagre",
    "Tidsgrense:",
    '.',
    false,
};

constexpr UiText kDanish = {
    {"MEGET LAV", "LAV", "NORMAL", "HØJ", "MEGET HØJ"},
    "Billigste",
    "t",
    "nu",
    "i dag",
    "i morgen",
    "Aktuel pris mangler",
    "Ingen Wi-Fi",
    "Genstart enheden for at konfigurere Wi-Fi",
    "Hentning mislykkedes",
    "Ingen priser",
    "Uret er ikke indstillet",
    "Ingen data fra Nord Pool",
    "Ugyldige prisdata",
    "Forbinder til Wi-Fi",
    "Henter priser",
    "Wi-Fi-opsætning",
    "1) Scan koden eller tilslut:",
    "Adgangskode:",
    "2) Åbn",
    "3) Vælg indstillinger og gem",
    "Tidsgrænse:",
    '.',
    false,
};

constexpr UiText kFinnish = {
    {"HYVIN HALPA", "HALPA", "NORMAALI", "KALLIS", "HYVIN KALLIS"},
    "Halvin",
    "h",
    "nyt",
    "tänään",
    "huomenna",
    "Nykyinen hinta puuttuu",
    "Ei Wi-Fi-yhteyttä",
    "Määritä Wi-Fi käynnistämällä laite uudelleen",
    "Haku epäonnistui",
    "Ei hintoja",
    "Kelloa ei ole asetettu",
    "Ei tietoja Nord Poolilta",
    "Virheelliset hintatiedot",
    "Yhdistetään Wi-Fiin",
    "Haetaan hintoja",
    "Wi-Fi-asetukset",
    "1) Skannaa koodi tai yhdistä:",
    "Salasana:",
    "2) Avaa",
    "3) Valitse asetukset ja tallenna",
    "Aikaraja:",
    '.',
    false,
};

constexpr UiText kEstonian = {
    {"VÄGA ODAV", "ODAV", "TAVALINE", "KALLIS", "VÄGA KALLIS"},
    "Odavaim",
    "h",
    "nüüd",
    "täna",
    "homme",
    "Praegune hind puudub",
    "Wi-Fi puudub",
    "Wi-Fi seadistamiseks taaskäivita seade",
    "Laadimine ebaõnnestus",
    "Hinnad puuduvad",
    "Kell on seadmata",
    "Nord Pooli andmed puuduvad",
    "Vigased hinnaandmed",
    "Wi-Fi-ga ühendamine",
    "Hindade laadimine",
    "Wi-Fi seadistamine",
    "1) Skanni kood või ühendu:",
    "Parool:",
    "2) Ava",
    "3) Vali seaded ja salvesta",
    "Ajalimiit:",
    '.',
    false,
};

constexpr UiText kLatvian = {
    {"ĻOTI ZEMA", "ZEMA", "VIDĒJA", "AUGSTA", "ĻOTI AUGSTA"},
    "Lētākās",
    "h",
    "tagad",
    "šodien",
    "rīt",
    "Nav pašreizējās cenas",
    "Nav Wi-Fi",
    "Restartējiet ierīci, lai iestatītu Wi-Fi",
    "Ielāde neizdevās",
    "Nav cenu",
    "Pulkstenis nav iestatīts",
    "Nav Nord Pool datu",
    "Nederīgi cenu dati",
    "Savienojas ar Wi-Fi",
    "Ielādē cenas",
    "Wi-Fi iestatīšana",
    "1) Skenējiet kodu vai pievienojieties:",
    "Parole:",
    "2) Atveriet",
    "3) Izvēlieties iestatījumus un saglabājiet",
    "Laika limits:",
    '.',
    false,
};

constexpr UiText kLithuanian = {
    {"LABAI MAŽA", "MAŽA", "VIDUTINĖ", "DIDELĖ", "LABAI DIDELĖ"},
    "Pigiausios",
    "h",
    "dabar",
    "šiandien",
    "rytoj",
    "Nėra dabartinės kainos",
    "Nėra Wi-Fi",
    "Wi-Fi nustatysite paleidę iš naujo",
    "Nepavyko gauti kainų",
    "Nėra kainų",
    "Laikrodis nenustatytas",
    "Nėra Nord Pool duomenų",
    "Netinkami kainų duomenys",
    "Jungiamasi prie Wi-Fi",
    "Gaunamos kainos",
    "Wi-Fi nustatymas",
    "1) Nuskaitykite kodą arba junkitės:",
    "Slaptažodis:",
    "2) Atidarykite",
    "3) Pasirinkite nustatymus ir išsaugokite",
    "Laiko riba:",
    '-',
    true,
};

struct AreaText {
  const char *country;
  const UiText &text;
};

// The first two letters of a price area are its country code.
const AreaText kAreaTexts[] = {
    {"SE", kSwedish},  {"NO", kNorwegian}, {"DK", kDanish},     {"FI", kFinnish},
    {"EE", kEstonian}, {"LV", kLatvian},   {"LT", kLithuanian},
};
} // namespace

const UiText &uiTextForArea(const char *area) {
  for (const AreaText &entry : kAreaTexts) {
    if (!strncmp(area, entry.country, 2))
      return entry.text;
  }
  return kSwedish;
}
