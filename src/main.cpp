#include <Arduino.h>
#include <WiFi.h>
#include <FirebaseESP32.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <PubSubClient.h>   // <-- NUEVO: para Node-RED / ThingSpeak

// --- CREDENCIALES ---
#define WIFI_SSID "Wokwi-GUEST"
#define WIFI_PASSWORD ""
#define FIREBASE_HOST "https://logistica-iot-default-rtdb.firebaseio.com/"
#define FIREBASE_AUTH "1AwDhgf3AvPuH5dNbWoXhIyyyOATHfAwyOtUgMeE"

// --- MQTT (Node-RED) ---
#define MQTT_SERVER "broker.hivemq.com"
#define MQTT_PORT 1883
#define MQTT_TOPIC "logisticaiot/lecturas"
#define MQTT_CLIENT_ID "esp32-logistica-iot"

// --- PINES ---
#define SS_1 5
#define RST_1 27
#define SS_2 16
#define RST_2 26
#define SS_3 17
#define RST_3 25

MFRC522 rfid1(SS_1, RST_1);
MFRC522 rfid2(SS_2, RST_2);
MFRC522 rfid3(SS_3, RST_3);
LiquidCrystal_I2C lcd(0x27, 16, 2);

const int ledVerde = 2, ledRojo = 4, buzzer = 15, canalBuzzer = 0;

FirebaseData fbdo;
FirebaseConfig config;
FirebaseAuth auth;

WiFiClient espClient;               // <-- NUEVO
PubSubClient mqttClient(espClient); // <-- NUEVO

// --- PROTOTIPOS ---
void procesarLectura(String uid, int zonaID);
void revisarLectores();
void revisarSerialManual();
void enviarAlerta(String uid, String tipo, String mensaje);
void conectarMQTT();                                                       // <-- NUEVO
void publicarMQTT(String uid, String zona, bool alerta, String mensaje);   // <-- NUEVO

void setup() {
  Serial.begin(115200);
  SPI.begin();
  rfid1.PCD_Init(); rfid2.PCD_Init(); rfid3.PCD_Init();
  lcd.init(); lcd.backlight();
  pinMode(ledVerde, OUTPUT); pinMode(ledRojo, OUTPUT);

  // API antigua de LEDC (core 2.x): primero configurar el canal, luego asociarlo al pin
  ledcSetup(canalBuzzer, 2000, 8);      // canal, frecuencia inicial, resolución en bits
  ledcAttachPin(buzzer, canalBuzzer);   // pin, canal

  lcd.print("Conectando WiFi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }

  Serial.println("\nWiFi OK. Conectando Firebase...");
  config.host = FIREBASE_HOST;
  config.signer.tokens.legacy_token = FIREBASE_AUTH;
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  // --- NUEVO: iniciar MQTT ---
  mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
  conectarMQTT();

  lcd.clear(); lcd.print("Sistema Online");
  delay(2000); lcd.clear(); lcd.print("Esperando...");
}

void loop() {
  if (!mqttClient.connected()) {   // <-- NUEVO
    conectarMQTT();
  }
  mqttClient.loop();               // <-- NUEVO

  revisarLectores();
  revisarSerialManual();
}

// --- NUEVO: Conexión MQTT ---
void conectarMQTT() {
  int intentos = 0;
  while (!mqttClient.connected() && intentos < 5) {
    Serial.print("Conectando a MQTT...");
    if (mqttClient.connect(MQTT_CLIENT_ID)) {
      Serial.println("conectado!");
    } else {
      Serial.print("fallo, rc=");
      Serial.print(mqttClient.state());
      Serial.println(" reintentando...");
      delay(1000);
      intentos++;
    }
  }
}

// --- NUEVO: Publicar evento en MQTT para Node-RED ---
void publicarMQTT(String uid, String zona, bool alerta, String mensaje) {
  String payload = "{";
  payload += "\"uid\":\"";
  payload += uid;
  payload += "\",";
  payload += "\"zona\":\"";
  payload += zona;
  payload += "\",";
  payload += "\"alerta\":";
  payload += (alerta ? "true" : "false");
  payload += ",";
  payload += "\"mensaje\":\"";
  payload += mensaje;
  payload += "\",";
  payload += "\"timestamp\":";
  payload += String(millis());
  payload += "}";

  mqttClient.publish(MQTT_TOPIC, payload.c_str());
  Serial.print("MQTT publicado: ");
  Serial.println(payload);
}

// --- FUNCIÓN DE ALERTAS ---
void enviarAlerta(String uid, String tipo, String mensaje) {
  FirebaseJson json;
  FirebaseJson ts;

  ts.add(".sv", "timestamp");

  json.add("idTag", uid);
  json.add("tipo", tipo);
  json.add("mensaje", mensaje);
  json.set("timestamp", ts);

  if (Firebase.pushJSON(fbdo, "/log_alertas", json)) {
    Serial.println(">>> ALERTA ENVIADA A FIREBASE");
  } else {
    Serial.print("Error Firebase: ");
    Serial.println(fbdo.errorReason());
  }

  publicarMQTT(uid, tipo, true, mensaje);   // <-- NUEVO: también avisa a Node-RED
}

void procesarLectura(String uid, int zonaDeseada) {
  uid.toUpperCase();
  uid.replace(" ", "");
  uid.trim();

  String nombres[] = {"ENTRADA", "PASILLO", "SALIDA"};
  String path = "/productos/" + uid;

  Serial.println("\n--- VALIDANDO TAG ---");

  if (Firebase.ready() && Firebase.pathExisted(fbdo, path)) {
    int estadoActual = 0;
    if (Firebase.getInt(fbdo, path + "/estado_id")) {
      estadoActual = fbdo.intData();
    }

    bool pasoValido = false;
    if (zonaDeseada == 0) pasoValido = true;
    else if (zonaDeseada == 1 && (estadoActual == 1 || estadoActual == 0)) pasoValido = true;
    else if (zonaDeseada == 2 && (estadoActual == 2 || estadoActual == 1 || estadoActual == 3)) pasoValido = true;

    if (pasoValido) {
      String estadoWeb = "DENTRO";
      if (zonaDeseada == 2) {
        estadoWeb = "FUERA";
      }

      Firebase.setString(fbdo, path + "/ubicacion", estadoWeb);
      Firebase.setInt(fbdo, path + "/estado_id", zonaDeseada + 1);
      Firebase.setTimestamp(fbdo, path + "/ultimo_movimiento");

      Serial.println(">>> ACCESO CONCEDIDO. Enviado a Web: " + estadoWeb);
      digitalWrite(ledVerde, HIGH);
      lcd.clear(); lcd.print("OK: " + estadoWeb);

      String msgMqtt = "Acceso concedido: ";
      msgMqtt += estadoWeb;
      publicarMQTT(uid, nombres[zonaDeseada], false, msgMqtt); // <-- NUEVO

      delay(2000); digitalWrite(ledVerde, LOW);
    }
    else {
      String m = "Salto de flujo detectado. Intento: " + nombres[zonaDeseada] + " desde estado: " + String(estadoActual);
      enviarAlerta(uid, "FLUJO INVALIDO", m);

      digitalWrite(ledRojo, HIGH);
      ledcWriteTone(canalBuzzer, 1000);
      lcd.clear(); lcd.print("ERROR FLUJO");
      delay(2000);
      digitalWrite(ledRojo, LOW);
      ledcWriteTone(canalBuzzer, 0);
    }
  }
  else {
    enviarAlerta(uid, "DESCONOCIDO", "Tag no registrado leido en antena " + nombres[zonaDeseada]);

    digitalWrite(ledRojo, HIGH);
    ledcWriteTone(canalBuzzer, 1500);
    lcd.clear(); lcd.print("ID DESCONOCIDO");
    delay(2000);
    digitalWrite(ledRojo, LOW);
    ledcWriteTone(canalBuzzer, 0);
  }
  lcd.clear(); lcd.print("Esperando...");
}

void revisarLectores() {
  MFRC522* lectores[] = {&rfid1, &rfid2, &rfid3};
  for (int i = 0; i < 3; i++) {
    if (lectores[i]->PICC_IsNewCardPresent() && lectores[i]->PICC_ReadCardSerial()) {
      String uid = "";
      for (byte j = 0; j < lectores[i]->uid.size; j++) {
        uid += (lectores[i]->uid.uidByte[j] < 0x10 ? "0" : "");
        uid += String(lectores[i]->uid.uidByte[j], HEX);
      }
      procesarLectura(uid, i);
      lectores[i]->PICC_HaltA();
    }
  }
}

void revisarSerialManual() {
  if (Serial.available() > 0) {
    String comando = Serial.readStringUntil('\n');
    comando.trim();
    if (comando.equalsIgnoreCase("M")) {
      Serial.println("\n--- MODO MANUAL ---");
      Serial.println("ID:");
      while (Serial.available() == 0) { delay(10); }
      String id = Serial.readStringUntil('\n');
      Serial.println("Zona (0:ENT, 1:PAS, 2:SAL):");
      while (Serial.available() == 0) { delay(10); }
      int z = Serial.readStringUntil('\n').toInt();
      procesarLectura(id, z);
    }
  }
}