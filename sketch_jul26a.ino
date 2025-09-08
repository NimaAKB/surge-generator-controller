#include <WiFi.h>
#include <WebServer.h>

// Access Point settings
const char* ssid = "CapacitorBank"; // AP network name
const char* password = "12345678"; // AP password (minimum 8 characters)
IPAddress local_IP(192, 168, 1, 1); // Static IP for AP
IPAddress gateway(192, 168, 1, 1); // Gateway
IPAddress subnet(255, 255, 255, 0); // Subnet

// Relay pins
const int relayCharge = 26; // IN1: Charge
const int relayDischarge = 27; // IN2: Slow Discharge
const int relaySpark = 14; // IN3: Spark
const int relaySpare = 12; // IN4: Spare (unused)

// ADC pin for voltage reading
const int adcPin = 34;

// Control variables
float voltageMax = 3.2; // Maximum ADC voltage (3.2V = 5000V)
float voltageMinSpark = 3.14; // Minimum ADC voltage for spark (~4900V)
float voltageMaxSpark = 3.2; // Maximum ADC voltage for spark (~5000V)
int repeatCount = 0; // Number of cycles
int currentCycle = 0; // Current cycle
int successfulSparks = 0; // Number of successful sparks
int dischargeCount = 0; // Number of discharges
int errorCount = 0; // Number of errors
bool errorState = false; // Error state
bool chargeState = false; // Charge relay state
bool dischargeState = false; // Discharge relay state
bool sparkState = false; // Spark relay state
float lastAdcVoltage = 0.0; // Last ADC voltage
float lastCapacitorVoltage = 0.0; // Last capacitor voltage
bool isRunning = false; // Running state
String statusMessage = ""; // Status message for web interface

// Cycle history storage
struct CycleRecord {
  int cycleNumber;
  float adcVoltage;
  float capacitorVoltage;
  String result;
};
CycleRecord cycleHistory[100]; // Maximum 100 cycles
int historyCount = 0; // Number of stored records

// Voltage divider settings
const float R1 = 1000000000.0; // Resistor R1 (1GΩ)
const float R2 = 1000000.0; // Resistor R2 (1MΩ)
const float R3 = 1800000.0; // Resistor R3 (1.8MΩ)
const float R4 = 100000.0; // Resistor R4 (100kΩ)
const float errorCorrection = 1.0 / 1.14; // 14% error correction
const float adcMaxVoltage = 3.3; // Maximum ADC voltage (3.3V)
const int adcResolution = 4095; // ADC resolution (12-bit)
const float maxCapacitorVoltage = 5000.0; // Maximum capacitor voltage (5kV)

// Web server on port 80
WebServer server(80);

void setup() {
  Serial.begin(115200);

  // Set up relay pins
  pinMode(relayCharge, OUTPUT);
  pinMode(relayDischarge, OUTPUT);
  pinMode(relaySpark, OUTPUT);
  pinMode(relaySpare, OUTPUT);
  digitalWrite(relayCharge, HIGH); // Off (relays are Active Low)
  digitalWrite(relayDischarge, HIGH);
  digitalWrite(relaySpark, HIGH);
  digitalWrite(relaySpare, HIGH);

  // Set up Access Point with static IP
  WiFi.softAPConfig(local_IP, gateway, subnet);
  WiFi.softAP(ssid, password);
  delay(1000); // Wait for AP stability
  Serial.println("Access Point started");
  Serial.println("IP Address: " + WiFi.softAPIP().toString());

  // Web server routes
  server.on("/", HTTP_GET, handleRoot); // Mode selection page
  server.on("/auto", HTTP_GET, handleAuto); // Automatic mode
  server.on("/auto", HTTP_POST, handleSet); // Set cycle count
  server.on("/stop", HTTP_POST, handleStop); // Stop automatic process
  server.on("/summary", HTTP_GET, handleSummary); // Summary page
  server.on("/manual", HTTP_GET, handleManual); // Manual mode
  server.on("/charge", HTTP_POST, handleCharge); // Manual charge control
  server.on("/discharge", HTTP_POST, handleDischarge); // Manual discharge control
  server.on("/spark", HTTP_POST, handleSpark); // Manual spark control
  server.onNotFound(handleNotFound); // Handle 404 errors
  server.begin();
  Serial.println("Web server started");
}

void loop() {
  server.handleClient();

  if (isRunning && currentCycle < repeatCount && !errorState) {
    controlCapacitorBank();
    currentCycle++;
    if (currentCycle >= repeatCount) {
      isRunning = false; // Stop after completing cycles
      statusMessage = "All cycles completed";
    }
    delay(1000); // Delay between cycles
  }
}

// Handle 404 errors
void handleNotFound() {
  String message = "Not Found\n\n";
  message += "URI: ";
  message += server.uri();
  message += "\nMethod: ";
  message += (server.method() == HTTP_GET) ? "GET" : "POST";
  message += "\n";
  Serial.println("404 Error: " + message);
  server.send(404, "text/plain", message);
}

// Read capacitor voltage
float readVoltage() {
  int adcValue = analogRead(adcPin);
  float adcVoltage = (adcValue * adcMaxVoltage) / adcResolution;
  float capacitorVoltage = adcVoltage * (R3 + R4) / R4 * (R1 + R2) / R2 * errorCorrection;
  lastAdcVoltage = adcVoltage; // Store ADC voltage
  lastCapacitorVoltage = capacitorVoltage; // Store capacitor voltage
  return capacitorVoltage;
}

// Mode selection page
void handleRoot() {
  String html = "<!DOCTYPE html><html><head>";
  html += "<meta charset='UTF-8'>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1.0'>";
  html += "<title>Surge Generator</title>";
  html += "<style>";
  html += "body { font-family: 'Helvetica Neue', Arial, sans-serif; background-color: #ecf0f1; margin: 0; padding: 40px; }";
  html += "h1 { color: #2c3e50; text-align: center; font-size: 2.5em; margin-bottom: 30px; }";
  html += ".container { max-width: 700px; margin: 0 auto; background: #ffffff; padding: 30px; border-radius: 12px; box-shadow: 0 4px 12px rgba(0,0,0,0.1); }";
  html += ".btn { display: inline-block; padding: 12px 24px; font-size: 1.2em; margin: 15px; color: #fff; text-decoration: none; border-radius: 8px; transition: background-color 0.3s; }";
  html += ".auto-btn { background-color: #3498db; }";
  html += ".auto-btn:hover { background-color: #2980b9; }";
  html += ".manual-btn { background-color: #2ecc71; }";
  html += ".manual-btn:hover { background-color: #27ae60; }";
  html += "</style></head><body>";
  html += "<div class='container'>";
  html += "<h1>Surge Generator</h1>";
  html += "<h2>Select Mode</h2>";
  html += "<a href='/auto' class='btn auto-btn'>Automatic Mode</a>";
  html += "<a href='/manual' class='btn manual-btn'>Manual Mode</a>";
  html += "</div></body></html>";
  server.send(200, "text/html", html);
}

// Automatic mode page
void handleAuto() {
  String html = "<!DOCTYPE html><html><head>";
  html += "<meta charset='UTF-8'>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1.0'>";
  html += "<title>Surge Generator - Automatic</title>";
  html += "<style>";
  html += "body { font-family: 'Helvetica Neue', Arial, sans-serif; background-color: #ecf0f1; margin: 0; padding: 40px; }";
  html += "h1 { color: #2c3e50; text-align: center; font-size: 2.5em; margin-bottom: 20px; }";
  html += "h2 { color: #34495e; font-size: 1.5em; margin-top: 30px; }";
  html += ".container { max-width: 700px; margin: 0 auto; background: #ffffff; padding: 30px; border-radius: 12px; box-shadow: 0 4px 12px rgba(0,0,0,0.1); }";
  html += "table { width: 100%; border-collapse: collapse; margin-bottom: 30px; }";
  html += "th, td { padding: 12px; border: 1px solid #e0e0e0; text-align: left; font-size: 1em; }";
  html += "th { background-color: #34495e; color: #fff; }";
  html += "tr:nth-child(even) { background-color: #f9f9f9; }";
  html += ".form { display: flex; flex-direction: column; gap: 15px; }";
  html += "input[type='number'] { padding: 12px; font-size: 1em; border: 1px solid #e0e0e0; border-radius: 8px; }";
  html += "input[type='submit'] { padding: 12px; font-size: 1em; background-color: #3498db; color: #fff; border: none; border-radius: 8px; cursor: pointer; transition: background-color 0.3s; }";
  html += "input[type='submit']:hover { background-color: #2980b9; }";
  html += ".stop-btn { background-color: #e74c3c; }";
  html += ".stop-btn:hover { background-color: #c0392b; }";
  html += ".status-on { color: #2ecc71; font-weight: bold; }";
  html += ".status-off { color: #e74c3c; font-weight: bold; }";
  html += ".summary-btn { display: none; padding: 12px; font-size: 1em; background-color: #e67e22; color: #fff; border: none; border-radius: 8px; cursor: pointer; margin-top: 30px; text-align: center; text-decoration: none; }";
  html += ".summary-btn.show { display: block; }";
  html += ".summary-btn:hover { background-color: #d35400; }";
  html += ".back-btn { display: inline-block; padding: 12px; font-size: 1em; background-color: #7f8c8d; color: #fff; text-decoration: none; border-radius: 8px; margin-top: 20px; }";
  html += ".back-btn:hover { background-color: #6c7a89; }";
  html += ".status-message { color: #e74c3c; font-weight: bold; margin: 15px 0; }";
  html += "</style></head><body>";
  html += "<div class='container'>";
  html += "<h1>Surge Generator - Automatic</h1>";
  if (statusMessage != "") {
    html += "<p class='status-message'>" + statusMessage + "</p>";
  }
  html += "<table>";
  html += "<tr><th>Parameter</th><th>Value</th></tr>";
  html += "<tr><td>System Status</td><td>" + String(errorState ? "Error" : (isRunning ? "Running" : "Idle")) + "</td></tr>";
  html += "<tr><td>ADC Voltage</td><td>" + String(lastAdcVoltage, 2) + " V</td></tr>";
  html += "<tr><td>Capacitor Voltage</td><td>" + String(lastCapacitorVoltage, 0) + " V</td></tr>";
  html += "<tr><td>Charge Relay</td><td class='" + String(chargeState ? "status-on" : "status-off") + "'>" + String(chargeState ? "ON" : "OFF") + "</td></tr>";
  html += "<tr><td>Discharge Relay</td><td class='" + String(dischargeState ? "status-on" : "status-off") + "'>" + String(dischargeState ? "ON" : "OFF") + "</td></tr>";
  html += "<tr><td>Spark Relay</td><td class='" + String(sparkState ? "status-on" : "status-off") + "'>" + String(sparkState ? "ON" : "OFF") + "</td></tr>";
  html += "<tr><td>Successful Sparks</td><td>" + String(successfulSparks) + "</td></tr>";
  html += "<tr><td>Current Cycle</td><td>" + String(currentCycle) + " of " + String(repeatCount) + "</td></tr>";
  html += "</table>";
  html += "<h2>Cycle History</h2>";
  html += "<table>";
  html += "<tr><th>Cycle</th><th>ADC Voltage (V)</th><th>Capacitor Voltage (V)</th><th>Result</th></tr>";
  for (int i = 0; i < historyCount; i++) {
    html += "<tr>";
    html += "<td>" + String(cycleHistory[i].cycleNumber) + "</td>";
    html += "<td>" + String(cycleHistory[i].adcVoltage, 2) + "</td>";
    html += "<td>" + String(cycleHistory[i].capacitorVoltage, 0) + "</td>";
    html += "<td>" + cycleHistory[i].result + "</td>";
    html += "</tr>";
  }
  html += "</table>";
  if (!isRunning && currentCycle >= repeatCount && repeatCount > 0) {
    html += "<a href='/summary' class='summary-btn show'>Show Summary</a>";
  }
  html += "<h2>Control</h2>";
  html += "<form action='/auto' method='POST' class='form'>";
  html += "<label for='count'>Repeat Count:</label>";
  html += "<input type='number' name='count' id='count' min='1'>";
  html += "<input type='submit' value='Start'>";
  html += "</form>";
  if (isRunning) {
    html += "<form action='/stop' method='POST' class='form'>";
    html += "<input type='submit' value='Stop' class='stop-btn'>";
    html += "</form>";
  }
  html += "<a href='/' class='back-btn'>Back to Mode Selection</a>";
  html += "</div></body></html>";
  server.send(200, "text/html", html);
}

// Manual mode page
void handleManual() {
  readVoltage(); // Update voltages
  String html = "<!DOCTYPE html><html><head>";
  html += "<meta charset='UTF-8'>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1.0'>";
  html += "<meta http-equiv='refresh' content='2'>"; // Refresh every 2 seconds for voltage update
  html += "<title>Surge Generator - Manual Mode</title>";
  html += "<style>";
  html += "body { font-family: 'Helvetica Neue', Arial, sans-serif; background-color: #ecf0f1; margin: 0; padding: 40px; }";
  html += "h1 { color: #2c3e50; text-align: center; font-size: 2.5em; margin-bottom: 20px; }";
  html += "h2 { color: #34495e; font-size: 1.5em; margin-top: 30px; }";
  html += ".container { max-width: 700px; margin: 0 auto; background: #ffffff; padding: 30px; border-radius: 12px; box-shadow: 0 4px 12px rgba(0,0,0,0.1); }";
  html += "table { width: 100%; border-collapse: collapse; margin-bottom: 30px; }";
  html += "th, td { padding: 12px; border: 1px solid #e0e0e0; text-align: left; font-size: 1em; }";
  html += "th { background-color: #34495e; color: #fff; }";
  html += "tr:nth-child(even) { background-color: #f9f9f9; }";
  html += ".form { display: flex; flex-direction: column; gap: 15px; }";
  html += "input[type='submit'] { padding: 12px; font-size: 1em; color: #fff; border: none; border-radius: 8px; cursor: pointer; margin: 10px 0; transition: background-color 0.3s; }";
  html += ".charge-btn { background-color: #3498db; }";
  html += ".charge-btn:hover { background-color: #2980b9; }";
  html += ".discharge-btn { background-color: #e74c3c; }";
  html += ".discharge-btn:hover { background-color: #c0392b; }";
  html += ".spark-btn { background-color: #2ecc71; }";
  html += ".spark-btn:hover { background-color: #27ae60; }";
  html += ".back-btn { display: inline-block; padding: 12px; font-size: 1em; background-color: #7f8c8d; color: #fff; text-decoration: none; border-radius: 8px; margin-top: 30px; }";
  html += ".back-btn:hover { background-color: #6c7a89; }";
  html += ".status-message { color: #e74c3c; font-weight: bold; margin: 15px 0; }";
  html += "</style></head><body>";
  html += "<div class='container'>";
  html += "<h1>Surge Generator - Manual Mode</h1>";
  if (statusMessage != "") {
    html += "<p class='status-message'>" + statusMessage + "</p>";
  }
  html += "<table>";
  html += "<tr><th>Parameter</th><th>Value</th></tr>";
  html += "<tr><td>ADC Voltage</td><td>" + String(lastAdcVoltage, 2) + " V</td></tr>";
  html += "<tr><td>Capacitor Voltage</td><td>" + String(lastCapacitorVoltage, 0) + " V</td></tr>";
  html += "</table>";
  html += "<h2>Manual Control</h2>";
  html += "<form action='/charge' method='POST' class='form'>";
  html += "<input type='submit' value='Charge' class='charge-btn'>";
  html += "</form>";
  html += "<form action='/discharge' method='POST' class='form'>";
  html += "<input type='submit' value='Discharge' class='discharge-btn'>";
  html += "</form>";
  html += "<form action='/spark' method='POST' class='form'>";
  html += "<input type='submit' value='Spark' class='spark-btn'>";
  html += "</form>";
  html += "<a href='/' class='back-btn'>Back to Mode Selection</a>";
  html += "</div></body></html>";
  server.send(200, "text/html", html);
}

// Manual charge control
void handleCharge() {
  Serial.println("Received POST request for /charge");
  digitalWrite(relayCharge, LOW); // Turn on charge relay
  chargeState = true;
  dischargeState = false;
  sparkState = false;
  delay(2000); // Charge for 2 seconds
  digitalWrite(relayCharge, HIGH); // Turn off relay
  chargeState = false;
  readVoltage(); // Update voltages
  statusMessage = "Charge completed - Remaining Capacitor Voltage: " + String(lastCapacitorVoltage, 0) + " V";
  Serial.println("Manual Charge activated for 2 seconds");
  server.sendHeader("Location", "/manual"); // Redirect to manual page
  server.send(303); // HTTP 303 See Other for POST redirect
}

// Manual discharge control
void handleDischarge() {
  Serial.println("Received POST request for /discharge");
  digitalWrite(relayDischarge, LOW); // Turn on discharge relay
  dischargeState = true;
  chargeState = false;
  sparkState = false;
  delay(500); // Discharge for 500ms
  digitalWrite(relayDischarge, HIGH); // Turn off relay
  dischargeState = false;
  readVoltage(); // Update voltages
  statusMessage = "Discharge completed - Remaining Capacitor Voltage: " + String(lastCapacitorVoltage, 0) + " V";
  Serial.println("Manual Discharge activated for 500ms");
  server.sendHeader("Location", "/manual"); // Redirect to manual page
  server.send(303); // HTTP 303 See Other for POST redirect
}

// Manual spark control
void handleSpark() {
  Serial.println("Received POST request for /spark");
  digitalWrite(relaySpark, LOW); // Turn on spark relay
  sparkState = true;
  chargeState = false;
  dischargeState = false;
  delay(100); // Spark for 100ms
  digitalWrite(relaySpark, HIGH); // Turn off spark relay
  sparkState = false;
  readVoltage(); // Update voltages after spark
  statusMessage = "Spark completed - Remaining Capacitor Voltage: " + String(lastCapacitorVoltage, 0) + " V";
  Serial.println("Manual Spark activated for 100ms");
  delay(3000); // Wait 3 seconds
  digitalWrite(relayDischarge, LOW); // Turn on discharge relay
  dischargeState = true;
  delay(5000); // Discharge for 5 seconds
  digitalWrite(relayDischarge, HIGH); // Turn off discharge relay
  dischargeState = false;
  readVoltage(); // Update voltages after discharge
  statusMessage = "Spark and discharge completed - Remaining Capacitor Voltage: " + String(lastCapacitorVoltage, 0) + " V";
  Serial.println("Automatic Discharge after spark for 5 seconds");
  server.sendHeader("Location", "/manual"); // Redirect to manual page
  server.send(303); // HTTP 303 See Other for POST redirect
}

// Set cycle count and start automatic process
void handleSet() {
  if (server.hasArg("count")) {
    repeatCount = server.arg("count").toInt();
    currentCycle = 0;
    successfulSparks = 0;
    dischargeCount = 0;
    errorCount = 0;
    historyCount = 0;
    errorState = false;
    isRunning = true;
    statusMessage = "Starting cycles...";
    Serial.println("Repeat count set to: " + String(repeatCount));
  }
  server.sendHeader("Location", "/auto"); // Redirect to auto page
  server.send(303);
}

// Stop automatic process
void handleStop() {
  isRunning = false;
  digitalWrite(relayCharge, HIGH); // Turn off charge relay
  digitalWrite(relayDischarge, HIGH); // Turn off discharge relay
  digitalWrite(relaySpark, HIGH); // Turn off spark relay
  chargeState = false;
  dischargeState = false;
  sparkState = false;
  statusMessage = "Process stopped by user";
  Serial.println("Process stopped by user");
  server.sendHeader("Location", "/auto"); // Redirect to auto page
  server.send(303);
}

// Summary page (automatic mode)
void handleSummary() {
  String html = "<!DOCTYPE html><html><head>";
  html += "<meta charset='UTF-8'>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1.0'>";
  html += "<title>Surge Generator - Summary</title>";
  html += "<style>";
  html += "body { font-family: 'Helvetica Neue', Arial, sans-serif; background-color: #ecf0f1; margin: 0; padding: 40px; }";
  html += "h1 { color: #2c3e50; text-align: center; font-size: 2.5em; margin-bottom: 20px; }";
  html += ".container { max-width: 700px; margin: 0 auto; background: #ffffff; padding: 30px; border-radius: 12px; box-shadow: 0 4px 12px rgba(0,0,0,0.1); }";
  html += "table { width: 100%; border-collapse: collapse; margin-bottom: 30px; }";
  html += "th, td { padding: 12px; border: 1px solid #e0e0e0; text-align: left; font-size: 1em; }";
  html += "th { background-color: #34495e; color: #fff; }";
  html += "tr:nth-child(even) { background-color: #f9f9f9; }";
  html += "a { display: inline-block; padding: 12px; font-size: 1em; background-color: #3498db; color: #fff; text-decoration: none; border-radius: 8px; margin-top: 20px; }";
  html += "a:hover { background-color: #2980b9; }";
  html += "</style></head><body>";
  html += "<div class='container'>";
  html += "<h1>Surge Generator - Summary</h1>";
  html += "<table>";
  html += "<tr><th>Parameter</th><th>Value</th></tr>";
  html += "<tr><td>Total Cycles</td><td>" + String(repeatCount) + "</td></tr>";
  html += "<tr><td>Successful Sparks</td><td>" + String(successfulSparks) + "</td></tr>";
  html += "<tr><td>Discharges</td><td>" + String(dischargeCount) + "</td></tr>";
  html += "<tr><td>Errors</td><td>" + String(errorCount) + "</td></tr>";
  html += "</table>";
  html += "<a href='/auto'>Back to Automatic Mode</a>";
  html += "</div></body></html>";
  server.send(200, "text/html", html);
}

// Control capacitor bank (automatic mode)
void controlCapacitorBank() {
  String result = "";
  // Step 1: Discharge to ensure zero or near-zero voltage
  float capacitorVoltage = readVoltage();
  Serial.println("Cycle " + String(currentCycle + 1) + " - Initial Capacitor Voltage: " + String(capacitorVoltage, 0) + "V");
  if (capacitorVoltage > 50) { // Check if voltage is not near zero
    digitalWrite(relayDischarge, LOW); // Turn on discharge relay
    dischargeState = true;
    chargeState = false;
    sparkState = false;
    unsigned long dischargeStart = millis();
    while (millis() - dischargeStart < 2000) { // Discharge for up to 2 seconds
      capacitorVoltage = readVoltage();
      Serial.println("Discharging - Capacitor Voltage: " + String(capacitorVoltage, 0) + "V");
      if (capacitorVoltage <= 50) {
        break; // Exit if voltage is near zero
      }
      delay(100); // Check every 100ms
    }
    digitalWrite(relayDischarge, HIGH); // Turn off discharge relay
    dischargeState = false;
    dischargeCount++;
    Serial.println("Initial discharge performed");
    capacitorVoltage = readVoltage();
    Serial.println("After discharge - Capacitor Voltage: " + String(capacitorVoltage, 0) + "V");
    if (capacitorVoltage > 50) {
      statusMessage = "Error: Voltage not sufficiently discharged";
      Serial.println(statusMessage);
      errorState = true;
      errorCount++;
      result = "Error: Discharge Failed";
      if (historyCount < 100) {
        cycleHistory[historyCount].cycleNumber = currentCycle + 1;
        cycleHistory[historyCount].adcVoltage = lastAdcVoltage;
        cycleHistory[historyCount].capacitorVoltage = lastCapacitorVoltage;
        cycleHistory[historyCount].result = result;
        historyCount++;
      }
      return; // Exit function
    }
    statusMessage = "Device is ready to charge";
    Serial.println(statusMessage);
  } else {
    statusMessage = "Device is ready to charge";
    Serial.println(statusMessage);
  }

  // Step 2: Charging with monitoring
  digitalWrite(relayCharge, LOW); // Turn on charge relay
  chargeState = true;
  dischargeState = false;
  sparkState = false;
  float initialVoltage = capacitorVoltage;
  unsigned long startTime = millis();
  bool chargingError = false;
  while (millis() - startTime < 5000) { // Monitor for up to 5 seconds
    capacitorVoltage = readVoltage();
    Serial.println("Charging - Capacitor Voltage: " + String(capacitorVoltage, 0) + "V");
    if (capacitorVoltage <= initialVoltage) { // Check if voltage is not increasing
      statusMessage = "Charging error detected";
      Serial.println(statusMessage);
      digitalWrite(relayCharge, HIGH); // Turn off charge
      chargeState = false;
      digitalWrite(relayDischarge, LOW); // Turn on discharge
      dischargeState = true;
      delay(500); // Discharge for 500ms
      digitalWrite(relayDischarge, HIGH);
      dischargeState = false;
      dischargeCount++;
      statusMessage = "Device stopped due to charging error";
      Serial.println(statusMessage);
      errorState = true;
      errorCount++;
      result = "Error: Charging Failed";
      chargingError = true;
      break;
    }
    if (capacitorVoltage >= 4900) { // Stop charging if voltage reaches ~4900V
      break;
    }
    initialVoltage = capacitorVoltage; // Update initial for next check
    delay(100); // Check every 100ms
  }

  digitalWrite(relayCharge, HIGH); // Turn off charge
  chargeState = false;
  if (!chargingError) {
    capacitorVoltage = readVoltage();
    Serial.println("After charging - Capacitor Voltage: " + String(capacitorVoltage, 0) + "V");
    // Step 3: Check if voltage is near 5kV
    if (capacitorVoltage >= 4900 && capacitorVoltage <= 5000) {
      digitalWrite(relaySpark, LOW); // Turn on spark relay
      sparkState = true;
      delay(100); // Spark for 100ms
      digitalWrite(relaySpark, HIGH); // Turn off spark relay
      sparkState = false;
      successfulSparks++;
      result = "Spark";
      Serial.println("Spark generated! Successful sparks: " + String(successfulSparks));
      // Step 4: Check voltage after spark and discharge
      capacitorVoltage = readVoltage();
      Serial.println("After spark - Capacitor Voltage: " + String(capacitorVoltage, 0) + "V");
      if (capacitorVoltage > 50) {
        digitalWrite(relayDischarge, LOW); // Turn on discharge relay
        dischargeState = true;
        unsigned long dischargeStart = millis();
        while (millis() - dischargeStart < 2000) { // Discharge for up to 2 seconds
          capacitorVoltage = readVoltage();
          Serial.println("Discharging after spark - Capacitor Voltage: " + String(capacitorVoltage, 0) + "V");
          if (capacitorVoltage <= 50) {
            break; // Exit if voltage is near zero
          }
          delay(100); // Check every 100ms
        }
        digitalWrite(relayDischarge, HIGH); // Turn off discharge relay
        dischargeState = false;
        dischargeCount++;
        Serial.println("Discharge performed after spark");
        capacitorVoltage = readVoltage();
        if (capacitorVoltage > 50) {
          statusMessage = "Error: Voltage not sufficiently discharged after spark";
          Serial.println(statusMessage);
          errorState = true;
          errorCount++;
          result = "Error: Post-Spark Discharge Failed";
        }
      }
    } else {
      statusMessage = "Error: Voltage not in spark range (4900-5000V)";
      Serial.println(statusMessage);
      errorState = true;
      errorCount++;
      result = "Error: Voltage Out of Range";
      digitalWrite(relayDischarge, LOW); // Turn on discharge
      dischargeState = true;
      delay(500); // Discharge for 500ms
      digitalWrite(relayDischarge, HIGH);
      dischargeState = false;
      dischargeCount++;
    }
  }

  // Save to history
  if (historyCount < 100) {
    cycleHistory[historyCount].cycleNumber = currentCycle + 1;
    cycleHistory[historyCount].adcVoltage = lastAdcVoltage;
    cycleHistory[historyCount].capacitorVoltage = lastCapacitorVoltage;
    cycleHistory[historyCount].result = result;
    historyCount++;
  }
}
//http://arduino.esp8266.com/stable/package_esp8266com_index.json
//https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
