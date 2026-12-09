// Sistema IoT de control de acceso y aforo (ESP32 + MQTT)
// Dos sensores HC-SR04 detectan la direccion (entrada/salida), el ESP32 lleva el
// contador y publica eventos por MQTT. Tambien recibe comandos desde el dashboard.

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <WiFi.h>
#include <PubSubClient.h>

#define TRIG_A 5
#define ECHO_A 18
#define TRIG_B 19
#define ECHO_B 23
#define LED_VERDE 25
#define LED_ROJO 26
#define BUZZER 27
#define BTN_RESET 14

// ---- Config red / MQTT ----
const char* WIFI_SSID   = "Wokwi-GUEST";
const char* WIFI_PASS   = "";
const char* MQTT_SERVER = "broker.hivemq.com";
const int   MQTT_PORT   = 1883;

// IMPORTANTE: el broker es publico. Usa un prefijo propio y unico, SIN barra final.
const String BASE       = "uni/aforo/juan-lotero-7x";
const String T_EVENTO   = BASE + "/evento";
const String T_ESTADO   = BASE + "/estado";
const String T_COMANDO  = BASE + "/comando";

WiFiClient espClient;
PubSubClient mqtt(espClient);
unsigned long ultimoIntentoMqtt = 0;

LiquidCrystal_I2C lcd(0x27, 16, 2);

int aforo = 0;
int aforoMax = 5;
const int UMBRAL_CM = 60;              // menos de esto = hay alguien frente al sensor
const unsigned long VENTANA_MS = 2000; // tiempo maximo entre el sensor A y el B

// Maquina de estados para detectar la direccion
enum Estado { REPOSO, A_PRIMERO, B_PRIMERO, ESPERA_LIBRE };
Estado estado = REPOSO;
unsigned long tInicio = 0;

long medirCm(int trig, int echo) {
  digitalWrite(trig, LOW);  delayMicroseconds(2);
  digitalWrite(trig, HIGH); delayMicroseconds(10);
  digitalWrite(trig, LOW);
  long d = pulseIn(echo, HIGH, 30000);
  if (d == 0) return 999;
  return d * 0.034 / 2;
}

void actualizarPantalla() {
  lcd.setCursor(0, 0);
  lcd.print("Aforo: ");
  lcd.print(aforo);
  lcd.print("/");
  lcd.print(aforoMax);
  lcd.print("   ");
  lcd.setCursor(0, 1);
  lcd.print(aforo >= aforoMax ? "** LLENO **    " : "Disponible      ");

  bool lleno = aforo >= aforoMax;
  digitalWrite(LED_ROJO, lleno);
  digitalWrite(LED_VERDE, !lleno);
  if (lleno) tone(BUZZER, 1000); else noTone(BUZZER);
}

void publicarEvento(const char* tipo) {
  if (!mqtt.connected()) return;
  char buf[100];
  snprintf(buf, sizeof(buf), "{\"tipo\":\"%s\",\"aforo\":%d,\"max\":%d}", tipo, aforo, aforoMax);
  mqtt.publish(T_EVENTO.c_str(), buf);
  mqtt.publish(T_ESTADO.c_str(), String(aforo).c_str(), true); // retenido
  Serial.println(String("MQTT -> ") + buf);
}

// Comandos desde el dashboard: "reset" o "max:8"
void onMensaje(char* topic, byte* payload, unsigned int len) {
  String msg;
  for (unsigned int i = 0; i < len; i++) msg += (char)payload[i];
  msg.trim();
  Serial.println("COMANDO <- " + msg);

  if (msg == "reset") {
    aforo = 0;
    actualizarPantalla();
    publicarEvento("reset");
  } else if (msg.startsWith("max:")) {
    int nuevo = msg.substring(4).toInt();
    if (nuevo > 0) {
      aforoMax = nuevo;
      actualizarPantalla();
      publicarEvento("config");
    }
  }
}

void conectarWifi() {
  Serial.print("Conectando WiFi");
  WiFi.begin(WIFI_SSID, WIFI_PASS, 6);
  while (WiFi.status() != WL_CONNECTED) { delay(250); Serial.print("."); }
  Serial.println(" OK");
}

void conectarMqtt() {
  if (millis() - ultimoIntentoMqtt < 5000) return;
  ultimoIntentoMqtt = millis();
  String id = "esp32-aforo-" + String(random(0xffff), HEX);
  if (mqtt.connect(id.c_str())) {
    mqtt.subscribe(T_COMANDO.c_str());
    Serial.println("MQTT conectado");
    publicarEvento("inicio");
  } else {
    Serial.println("MQTT fallo, rc=" + String(mqtt.state()));
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_A, OUTPUT); pinMode(ECHO_A, INPUT);
  pinMode(TRIG_B, OUTPUT); pinMode(ECHO_B, INPUT);
  pinMode(LED_VERDE, OUTPUT);
  pinMode(LED_ROJO, OUTPUT);
  pinMode(BUZZER, OUTPUT);
  pinMode(BTN_RESET, INPUT_PULLUP);
  lcd.init();
  lcd.backlight();
  actualizarPantalla();

  conectarWifi();
  mqtt.setServer(MQTT_SERVER, MQTT_PORT);
  mqtt.setCallback(onMensaje);
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    if (!mqtt.connected()) conectarMqtt();
    mqtt.loop();
  }

  bool a = medirCm(TRIG_A, ECHO_A) < UMBRAL_CM;
  bool b = medirCm(TRIG_B, ECHO_B) < UMBRAL_CM;

  switch (estado) {
    case REPOSO:
      if (a && !b)      { estado = A_PRIMERO; tInicio = millis(); }
      else if (b && !a) { estado = B_PRIMERO; tInicio = millis(); }
      break;

    case A_PRIMERO:               // A luego B = entrada
      if (b) {
        aforo++;
        estado = ESPERA_LIBRE;
        actualizarPantalla();
        publicarEvento("entrada");
      } else if (millis() - tInicio > VENTANA_MS) estado = REPOSO;
      break;

    case B_PRIMERO:               // B luego A = salida
      if (a) {
        if (aforo > 0) aforo--;
        estado = ESPERA_LIBRE;
        actualizarPantalla();
        publicarEvento("salida");
      } else if (millis() - tInicio > VENTANA_MS) estado = REPOSO;
      break;

    case ESPERA_LIBRE:            // antirrebote: esperar a que ambos se despejen
      if (!a && !b) estado = REPOSO;
      break;
  }

  if (digitalRead(BTN_RESET) == LOW) {
    aforo = 0;
    actualizarPantalla();
    publicarEvento("reset");
    delay(300);
  }
  delay(50);
}
