/*
 * Nimetus: Kuuliralli
 * Kirjeldus: Kolme mängijaga kuulilabürindi juhtimisprogramm
 * Autorid: Jaanus Peterson, Sander Ruut,
 *          Martin Sillandi, Georg Linnamägi
 * Õppeaine: Mehhatroonikasüsteemid (EMV5120)
 * Kuupäev: 27.11.2026
 * Versioon: v1.0
 * Mikrokontroller: Elegoo Mega 2560 R3
 * Elektriskeem: KR_01_v1
 */

// ============================================================
// 1. PROGRAMMIS KASUTATAVAD TEEGID
// ============================================================

#include <Servo.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <math.h>

// ============================================================
// 2. SISENDITE JA VÄLJUNDITE DEFINEERIMINE
// ============================================================

// Analoogsisendid - mängijate juhtkangid
#define SK01 A0
#define SK02 A1
#define SK03 A2

// Digitaalsisendid
#define SJ01 22         // Mängu lähtestusnupp
#define BR01 23         // Kuuli stardiandur
#define BR02 24         // Kuuli finišiandur

// Digitaalväljundid - servomootorid
#define MA01 10
#define MA02 11
#define MA03 12

// Digitaalväljundid - märgutuled
#define PF01 30         // Roheline LED
#define PF02 26         // Punane LED

// I2C-seadmete aadressid
#define BG01 0x68       // MPU6050 asendiandur
#define PH01 0x27       // LCD-ekraan 1
#define PH02 0x26       // LCD-ekraan 2
#define PH03 0x25       // LCD-ekraan 3

// ============================================================
// 3. SEADMETE OBJEKTIDE LOOMINE
// ============================================================

// Loome kolm servomootori objekti
Servo servo1;
Servo servo2;
Servo servo3;

// Loome kolm LCD-ekraani objekti
// Eeldame 16 veeru ja 2 reaga ekraane
LiquidCrystal_I2C lcd1(PH01, 16, 2);
LiquidCrystal_I2C lcd2(PH02, 16, 2);
LiquidCrystal_I2C lcd3(PH03, 16, 2);

// ============================================================
// 4. SEADISTATAVAD PARAMEETRID
// ============================================================

// Muuta true alles pärast mehaanika kalibreerimist
const bool servodLubatud = false;

// Andurite aktiivsed signaalitasemed
const byte startAktiivne = LOW;
const byte finisAktiivne = LOW;
const byte nuppAktiivne = HIGH;

// Servode esialgsed algasendid kraadides
const int servo1Alg = 90;
const int servo2Alg = 90;
const int servo3Alg = 90;

// Servode esialgsed liikumispiirid
const int servoMin = 80;
const int servoMax = 100;

// Servode liikumissuunad
// Vajadusel muuta väärtuseks -1
const int servo1Suund = 1;
const int servo2Suund = 1;
const int servo3Suund = 1;

// Juhtkangide keskasend ja surnud tsoon
const int juhtkangKesk = 512;
const int surnudTsoon = 60;

// Mängulaua esialgne maksimaalne kaldenurk
const float maxKalle = 5.0;

// Servode maksimaalne samm ühe juhtimistsükli jooksul
const float servoSamm = 0.5;

// Ajalised parameetrid millisekundites
const unsigned long ooteAeg = 60000;
const unsigned long servoIntervall = 20;
const unsigned long lcdIntervall = 200;
const unsigned long nupuViivitus = 30;

// ============================================================
// 5. GLOBAALSETE MUUTUJATE DEFINEERIMINE
// ============================================================

// Mängu võimalikud olekud
enum ManguOlek
{
    ALGSEADISTUS,
    STARDI_OOTAMINE,
    MANGIMINE,
    TULEMUSE_KUVAMINE,
    MANGU_LOPP,
    VIGA
};

// Programmi esialgne olek
ManguOlek manguOlek = ALGSEADISTUS;

// Juhtkangide väärtused
int juhtkang1 = 512;
int juhtkang2 = 512;
int juhtkang3 = 512;

// Servode kästud asendid kraadides
float servo1Asend = servo1Alg;
float servo2Asend = servo2Alg;
float servo3Asend = servo3Alg;

// Mängulaua mõõdetud kaldenurk
float kalleX = 0.0;
float kalleY = 0.0;
float koguKalle = 0.0;

// Ajamõõtmise muutujad
unsigned long stardiAeg = 0;
unsigned long manguAeg = 0;
unsigned long lopuAeg = 0;
unsigned long ooteAlgus = 0;

// Funktsioonide käivitamise ajad
unsigned long eelmineServoAeg = 0;
unsigned long eelmineLcdAeg = 0;

// Lähtestusnupu olekumuutujad
bool nupuEelmineOlek = false;
bool nupuStabiilneOlek = false;
unsigned long nupuMuutuseAeg = 0;

// Stardi- ja finišianduri olekud
bool startTuvastatud = false;
bool finisTuvastatud = false;

// Finišianduri aktiveerimise lubamine
bool finisLubatud = false;

// ============================================================
// 6. LCD-EKRAANIDE ÜHINE JUHTIMINE
// ============================================================

// Kuvame sama teate kõigil kolmel LCD-ekraanil
void kuvaTeade(const char* rida1, const char* rida2)
{
    lcd1.clear();
    lcd2.clear();
    lcd3.clear();

    lcd1.setCursor(0, 0);
    lcd2.setCursor(0, 0);
    lcd3.setCursor(0, 0);

    lcd1.print(rida1);
    lcd2.print(rida1);
    lcd3.print(rida1);

    lcd1.setCursor(0, 1);
    lcd2.setCursor(0, 1);
    lcd3.setCursor(0, 1);

    lcd1.print(rida2);
    lcd2.print(rida2);
    lcd3.print(rida2);
}

// ============================================================
// 7. SERVOMOOTORITE PEATAMINE
// ============================================================

// Lõpetame servodele juhtsignaalide saatmise
// See ei katkesta servode elektritoidet
void peataServod()
{
    servo1.detach();
    servo2.detach();
    servo3.detach();
}

// ============================================================
// 8. VEAOLEKU AKTIVEERIMINE
// ============================================================

// Peatame juhtimise ja kuvame veateate
void aktiveeriViga(const char* teade)
{
    peataServod();

    digitalWrite(PF01, LOW);
    digitalWrite(PF02, HIGH);

    manguOlek = VIGA;

    kuvaTeade("SUSTEEMI VIGA", teade);

    Serial.print("Viga: ");
    Serial.println(teade);
}

// ============================================================
// 9. ASENDIANDURI ALGSEADISTUS
// ============================================================

// Aktiveerime MPU6050 asendianduri
bool asendianduriAlgseadistus()
{
    Wire.beginTransmission(BG01);

    Wire.write(0x6B);    // Toitehalduse register
    Wire.write(0);       // Väljumine unerežiimist

    // Kontrollime, kas andur vastab
    return Wire.endTransmission() == 0;
}

// ============================================================
// 10. MÄNGULAUA KALDENURGA MÕÕTMINE
// ============================================================

// Loeme MPU6050 kiirendusanduri väärtused
bool asendiLugemine()
{
    Wire.beginTransmission(BG01);

    // Kiirendusanduri esimese registri aadress
    Wire.write(0x3B);

    if (Wire.endTransmission(false) != 0)
    {
        return false;
    }

    // Küsime kolmelt teljelt kokku kuus baiti
    if (Wire.requestFrom(BG01, 6, true) != 6)
    {
        return false;
    }

    // Loeme X-telje kiirenduse
    uint16_t xHi = Wire.read();
    uint16_t xLo = Wire.read();
    int16_t ax = (xHi << 8) | xLo;

    // Loeme Y-telje kiirenduse
    uint16_t yHi = Wire.read();
    uint16_t yLo = Wire.read();
    int16_t ay = (yHi << 8) | yLo;

    // Loeme Z-telje kiirenduse
    uint16_t zHi = Wire.read();
    uint16_t zLo = Wire.read();
    int16_t az = (zHi << 8) | zLo;

    float x = ax;
    float y = ay;
    float z = az;

    // Kontrollime, kas mõõdetud väärtused on kasutatavad
    float kiirendus = sqrt(x*x + y*y + z*z);

    if (kiirendus < 1000.0)
    {
        return false;
    }

    // Arvutame kaldenurgad X- ja Y-telje suhtes
    kalleX = atan2(y, sqrt(x*x + z*z)) * 180.0 / PI;
    kalleY = atan2(-x, sqrt(y*y + z*z)) * 180.0 / PI;

    // Arvutame mängulaua kogukalde
    // Eeldame, et anduri Z-telg on suunatud üles
    koguKalle = atan2(sqrt(x*x + y*y), z) * 180.0 / PI;

    return true;
}

// ============================================================
// 11. SERVODE JUHTSIGNAALE UUENDAV FUNKTSIOON
// ============================================================

// Saadame arvutatud asendid servomootoritele
void uuendaServosid()
{
    servo1Asend = constrain(servo1Asend, servoMin, servoMax);
    servo2Asend = constrain(servo2Asend, servoMin, servoMax);
    servo3Asend = constrain(servo3Asend, servoMin, servoMax);

    // Väljundeid juhime ainult pärast kalibreerimist
    if (servodLubatud)
    {
        servo1.write(round(servo1Asend));
        servo2.write(round(servo2Asend));
        servo3.write(round(servo3Asend));
    }
}

// ============================================================
// 12. MÄNGU ALGSEADISTUS
// ============================================================

// Nullime mänguaja ja viime servod algasendisse
void algseadistus()
{
    // Nullime ajamõõtmise muutujad
    stardiAeg = 0;
    manguAeg = 0;
    lopuAeg = 0;
    ooteAlgus = 0;

    // Nullime andurite olekud
    startTuvastatud = false;
    finisTuvastatud = false;
    finisLubatud = false;

    // Määrame servode algasendid
    servo1Asend = servo1Alg;
    servo2Asend = servo2Alg;
    servo3Asend = servo3Alg;

    // Kontrollime asendianduri töötamist
    if (!asendiLugemine())
    {
        aktiveeriViga("IMU ANDUR");
        return;
    }

    // Kontrollime algasendi kaldenurka
    if (koguKalle > maxKalle)
    {
        aktiveeriViga("LAUA KALLE");
        return;
    }

    // Ühendame servod kontrolleri väljunditega
    if (servodLubatud)
    {
        servo1.attach(MA01);
        servo2.attach(MA02);
        servo3.attach(MA03);
    }

    // Saadame servodele algasendi käsud
    uuendaServosid();

    // Ootame servode liikumist algasendisse
    delay(1000);

    // Kontrollime uuesti mängulaua asendit
    if (!asendiLugemine() || koguKalle > maxKalle)
    {
        aktiveeriViga("ALGASEND");
        return;
    }

    // Punane LED näitab, et mäng veel ei käi
    digitalWrite(PF01, LOW);
    digitalWrite(PF02, HIGH);

    // Kuvame mängijatele starditeate
    kuvaTeade("KUULIRALLI", "ASETA KUUL");

    Serial.println("Mangu algseadistus lopetatud.");

    // Liigume stardi ootamise olekusse
    manguOlek = STARDI_OOTAMINE;
}

// ============================================================
// 13. LÄHTESTUSNUPU SJ01 KONTROLL
// ============================================================

// Tuvastame nupu uue vajutuse
// Filtreerime mehaaniliste kontaktide võnkumise
bool nupuKontroll()
{
    bool nupuOlek = digitalRead(SJ01) == nuppAktiivne;

    // Kontrollime, kas nupu olek on muutunud
    if (nupuOlek != nupuEelmineOlek)
    {
        nupuMuutuseAeg = millis();
        nupuEelmineOlek = nupuOlek;
    }

    // Kontrollime, kas uus olek on püsinud piisavalt kaua
    if (millis() - nupuMuutuseAeg >= nupuViivitus)
    {
        if (nupuOlek != nupuStabiilneOlek)
        {
            nupuStabiilneOlek = nupuOlek;

            // Tagastame true ainult vajutamise hetkel
            if (nupuStabiilneOlek)
            {
                return true;
            }
        }
    }

    return false;
}

// ============================================================
// 14. STARDIANDURI BR01 KONTROLL
// ============================================================

// Kontrollime kuuli olemasolu stardialas
void stardiKontroll()
{
    startTuvastatud = digitalRead(BR01) == startAktiivne;

    if (startTuvastatud)
    {
        // Salvestame mängu algusaja
        stardiAeg = millis();

        // Nullime jooksva mänguaja
        manguAeg = 0;

        // Väldime kohest finišit, kui andur on juba aktiivne
        finisLubatud = digitalRead(BR02) != finisAktiivne;

        // Roheline LED näitab mängu käivitumist
        digitalWrite(PF01, HIGH);
        digitalWrite(PF02, LOW);

        kuvaTeade("MANG KAIB", "AEG: 0.0 s");

        Serial.println("Kuul tuvastatud. Mang algas.");

        // Liigume mängimise olekusse
        manguOlek = MANGIMINE;
    }
}

// ============================================================
// 15. JUHTKANGIDE SK01-SK03 LUGEMINE
// ============================================================

// Loeme kõigi kolme juhtkangi analoogsignaalid
void juhtkangideLugemine()
{
    juhtkang1 = analogRead(SK01);
    juhtkang2 = analogRead(SK02);
    juhtkang3 = analogRead(SK03);
}

// ============================================================
// 16. JUHTKANGI VÄÄRTUSE TEISENDAMINE
// ============================================================

// Teisendame juhtkangi väärtuse servo liikumissammuks
float arvutaServoSamm(int juhtkang)
{
    int erinevus = juhtkang - juhtkangKesk;

    // Keskasendis servo uut liikumiskäsku ei saa
    if (abs(erinevus) <= surnudTsoon)
    {
        return 0.0;
    }

    // Arvutame liikumise suuruse ja suuna
    float samm = (float)erinevus / 512.0 * servoSamm;

    return constrain(samm, -servoSamm, servoSamm);
}

// ============================================================
// 17. SERVOMOOTORITE MA01-MA03 JUHTIMINE
// ============================================================

// Juhime kolme servot vastavalt juhtkangide asenditele
void servodeJuhtimine()
{
    // Uuendame servode käske iga 20 ms järel
    if (millis() - eelmineServoAeg < servoIntervall)
    {
        return;
    }

    eelmineServoAeg = millis();

    // Loeme mängulaua tegelikku kaldenurka
    if (!asendiLugemine())
    {
        aktiveeriViga("IMU ANDUR");
        return;
    }

    // Kaldepiiri ületamisel lõpetame juhtimise
    if (koguKalle > maxKalle)
    {
        aktiveeriViga("KALDE PIIR");
        return;
    }

    // Arvutame kolme mängija soovitud liikumised
    float samm1 = arvutaServoSamm(juhtkang1);
    float samm2 = arvutaServoSamm(juhtkang2);
    float samm3 = arvutaServoSamm(juhtkang3);

    // Eemaldame ühise vertikaalsuunalise liikumise komponendi
    // Keskne sfääriline liigend hoiab laua keskpunkti paigal
    float keskmine = (samm1 + samm2 + samm3) / 3.0;

    samm1 = samm1 - keskmine;
    samm2 = samm2 - keskmine;
    samm3 = samm3 - keskmine;

    // Arvutame servode uued soovitud asendid
    float uusAsend1 = servo1Asend + samm1 * servo1Suund;
    float uusAsend2 = servo2Asend + samm2 * servo2Suund;
    float uusAsend3 = servo3Asend + samm3 * servo3Suund;

    // Kontrollime kõigi servode liikumispiire
    // Kui üks jõuaks piirist üle, ei muuda me ühegi asendit
    if (uusAsend1 < servoMin || uusAsend1 > servoMax ||
        uusAsend2 < servoMin || uusAsend2 > servoMax ||
        uusAsend3 < servoMin || uusAsend3 > servoMax)
    {
        return;
    }

    // Salvestame uued kästud asendid
    servo1Asend = uusAsend1;
    servo2Asend = uusAsend2;
    servo3Asend = uusAsend3;

    // Saadame juhtsignaalid servomootoritele
    uuendaServosid();
}

// ============================================================
// 18. MÄNGUAJA MÕÕTMINE
// ============================================================

// Arvutame mängu algusest möödunud aja
void ajaMootmine()
{
    manguAeg = millis() - stardiAeg;
}

// ============================================================
// 19. SERVODE ASENDI ARVUTAMINE PROTSENTIDES
// ============================================================

// Teisendame servo kästud asendi vahemikku 0-100%
int servoProtsent(float asend)
{
    float protsent;

    protsent = (asend - servoMin) /
               (servoMax - servoMin) * 100.0;

    return constrain((int)round(protsent), 0, 100);
}

// ============================================================
// 20. LCD-EKRAANIDE JUHTIMINE
// ============================================================

// Kuvame ühel ekraanil mänguaja ja servo kästud asendi
void kuvaManguInfo(LiquidCrystal_I2C &lcd,
                  int mangija,
                  float servoAsend)
{
    lcd.setCursor(0, 0);
    lcd.print("Aeg:            ");

    lcd.setCursor(5, 0);
    lcd.print(manguAeg / 1000.0, 1);
    lcd.print("s");

    lcd.setCursor(0, 1);
    lcd.print("                ");

    lcd.setCursor(0, 1);
    lcd.print("Servo ");
    lcd.print(mangija);
    lcd.print(": ");
    lcd.print(servoProtsent(servoAsend));
    lcd.print("%");
}

// Uuendame kõigi kolme mängija LCD-ekraane
void ekraanideJuhtimine()
{
    // Piirame ekraanide uuendamise sagedust
    if (millis() - eelmineLcdAeg < lcdIntervall)
    {
        return;
    }

    eelmineLcdAeg = millis();

    // Kuvame mänguaja ja vastava servo asendi
    kuvaManguInfo(lcd1, 1, servo1Asend);
    kuvaManguInfo(lcd2, 2, servo2Asend);
    kuvaManguInfo(lcd3, 3, servo3Asend);
}

// ============================================================
// 21. LÕPPTULEMUSE KUVAMINE
// ============================================================

// Kuvame ühe LCD-ekraani peal lõpptulemuse
void kuvaLoppaeg(LiquidCrystal_I2C &lcd)
{
    lcd.clear();

    lcd.setCursor(0, 0);
    lcd.print("FINIS!");

    lcd.setCursor(0, 1);
    lcd.print("Aeg: ");
    lcd.print(lopuAeg / 1000.0, 2);
    lcd.print("s");
}

// ============================================================
// 22. FINIŠIANDURI BR02 KONTROLL
// ============================================================

// Kontrollime, kas kuul on jõudnud finišisse
void finisiKontroll()
{
    finisTuvastatud = digitalRead(BR02) == finisAktiivne;

    // Lubame finiši alles pärast vaba anduri tuvastamist
    if (!finisTuvastatud)
    {
        finisLubatud = true;
    }

    if (finisTuvastatud && finisLubatud)
    {
        // Peatame ajamõõtmise ja salvestame lõpptulemuse
        lopuAeg = millis() - stardiAeg;
        manguAeg = lopuAeg;

        // Lõpetame uute liikumiskäskude andmise servodele
        // Servod jäävad viimati kästud asendit hoidma

        // Muudame märgutulede olekut
        digitalWrite(PF01, LOW);
        digitalWrite(PF02, HIGH);

        // Kuvame lõpptulemuse kõigil LCD-ekraanidel
        kuvaLoppaeg(lcd1);
        kuvaLoppaeg(lcd2);
        kuvaLoppaeg(lcd3);

        // Kuvame tulemuse Serial Monitoris
        Serial.print("Mangu loppaeg: ");
        Serial.print(lopuAeg / 1000.0, 2);
        Serial.println(" sekundit");

        // Käivitame üheminutilise ootetaimeri
        ooteAlgus = millis();

        // Liigume tulemuse kuvamise olekusse
        manguOlek = TULEMUSE_KUVAMINE;
    }
}

// ============================================================
// 23. ÜHEMINUTILISE OOTETAIMERI KONTROLL
// ============================================================

// Kontrollime pärast finišit möödunud aega
void ootetaimer()
{
    if (millis() - ooteAlgus >= ooteAeg)
    {
        // Viime programmi mängu lõpu olekusse
        manguOlek = MANGU_LOPP;

        // Lõpetame servode juhtsignaalide saatmise
        peataServod();

        // Kuvame mängu lõpetamise teate
        kuvaTeade("MANG LOPPENUD", "RESET: SJ01");

        digitalWrite(PF01, LOW);
        digitalWrite(PF02, HIGH);

        Serial.println("Uheminutiline ooteaeg loppes.");
    }
}

// ============================================================
// 24. KONTROLLERI ALGSEADISTAMINE
// ============================================================

void setup()
{
    // Käivitame andmeside arvutiga
    Serial.begin(9600);

    // Käivitame I2C-andmeside
    Wire.begin();

    // Väldime I2C-andmeside lõputut blokeerumist
    #if defined(WIRE_HAS_TIMEOUT)
        Wire.setWireTimeout(25000, true);
    #endif

    // Defineerime digitaalsisendid
    // SJ01 vajab skeemile vastavat välist pull-down takistit
    pinMode(SJ01, INPUT);
    pinMode(BR01, INPUT);
    pinMode(BR02, INPUT);

    // Defineerime LED-väljundid
    pinMode(PF01, OUTPUT);
    pinMode(PF02, OUTPUT);

    // Lülitame alguses mõlemad LED-id välja
    digitalWrite(PF01, LOW);
    digitalWrite(PF02, LOW);

    // Algseadistame kolm LCD-ekraani
    lcd1.init();
    lcd2.init();
    lcd3.init();

    // Lülitame sisse ekraanide taustvalgustuse
    lcd1.backlight();
    lcd2.backlight();
    lcd3.backlight();

    // Kuvame seadme käivitamise teate
    kuvaTeade("KUULIRALLI", "KAIVITAMINE");

    // Algseadistame asendianduri
    if (!asendianduriAlgseadistus())
    {
        aktiveeriViga("IMU ANDUR");
        return;
    }

    // Anname asendiandurile stabiliseerumiseks aega
    delay(500);

    // Teavitame, kui servode väljundid on keelatud
    if (!servodLubatud)
    {
        Serial.println("TESTREZIIM: servode valjundid keelatud.");
    }

    // Käivitame mängu algseadistuse
    algseadistus();
}

// ============================================================
// 25. PROGRAMMI PÕHITSÜKKEL
// ============================================================

void loop()
{
    // Kontrollime igas programmitsüklis lähtestusnuppu
    bool resetVajutatud = nupuKontroll();

    // Valime tegevused vastavalt mängu olekule
    switch (manguOlek)
    {
        // ----------------------------------------------------
        // OLEK 1: Mängu algseadistus
        // ----------------------------------------------------

        case ALGSEADISTUS:

            algseadistus();

            break;

        // ----------------------------------------------------
        // OLEK 2: Kuuli ootamine stardialas
        // ----------------------------------------------------

        case STARDI_OOTAMINE:

            if (resetVajutatud)
            {
                algseadistus();
                break;
            }

            // Kontrollime stardiandurit BR01
            stardiKontroll();

            break;

        // ----------------------------------------------------
        // OLEK 3: Mängimine
        // ----------------------------------------------------

        case MANGIMINE:

            // Kontrollime lähtestusnuppu SJ01
            if (resetVajutatud)
            {
                manguOlek = ALGSEADISTUS;
                break;
            }

            // Loeme kolme juhtkangi asendid
            juhtkangideLugemine();

            // Kontrollime finišiandurit BR02
            finisiKontroll();

            // Kui finiš tuvastati, lõpetame mängu juhtimise
            if (manguOlek != MANGIMINE)
            {
                break;
            }

            // Juhime kolme servomootorit
            servodeJuhtimine();

            // Vea korral ei jätka mängu juhtimist
            if (manguOlek == VIGA)
            {
                break;
            }

            // Arvutame jooksva mänguaja
            ajaMootmine();

            // Uuendame kolme LCD-ekraani
            ekraanideJuhtimine();

            break;

        // ----------------------------------------------------
        // OLEK 4: Lõpptulemuse kuvamine
        // ----------------------------------------------------

        case TULEMUSE_KUVAMINE:

            // Kontrollime, kas soovitakse alustada uut mängu
            if (resetVajutatud)
            {
                manguOlek = ALGSEADISTUS;
                break;
            }

            // Kontrollime üheminutilist ootetaimerit
            ootetaimer();

            break;

        // ----------------------------------------------------
        // OLEK 5: Mängu lõpp
        // ----------------------------------------------------

        case MANGU_LOPP:

            // Uus mäng algab ainult lähtestusnupu vajutamisel
            if (resetVajutatud)
            {
                manguOlek = ALGSEADISTUS;
            }

            break;

        // ----------------------------------------------------
        // OLEK 6: Süsteemi viga
        // ----------------------------------------------------

        case VIGA:

            // Veaolekus ei juhita servomootoreid
            // Lähtestamiseks kasutatakse nuppu SJ01

            if (resetVajutatud)
            {
                if (asendianduriAlgseadistus())
                {
                    manguOlek = ALGSEADISTUS;
                }
            }

            break;
    }
}

// ============================================================
// PROGRAMMI LÕPP
// ============================================================
