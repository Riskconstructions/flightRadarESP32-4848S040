#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>

// Bambu Lab A1 status, read over the printer's local MQTT server.

struct AmsSlot {
  bool present = false;
  char type[12] = "";            // "PLA"
  char brand[24] = "";           // "Bambu PLA Basic"
  uint32_t rgb = 0;              // 0xRRGGBB
  int remain = -1;               // per cent left, -1 when not known
};

struct PrinterState {
  bool configured = false;       // BAMBU_* set in config.h
  bool connected = false;        // MQTT session is up
  bool valid = false;            // at least one report has arrived
  uint32_t updatedMs = 0;        // millis() of the last report
  char status[48] = "";          // what the connection is doing, or why it failed
  char state[12] = "";           // IDLE, RUNNING, PAUSE, FINISH, FAILED, PREPARE
  char job[48] = "";
  int percent = -1, remainingMin = -1, layer = -1, totalLayers = -1;
  float nozzle = NAN, nozzleTarget = NAN, bed = NAN, bedTarget = NAN, nozzleDia = NAN;   // Celsius, mm
  int speedLevel = -1;           // 1 silent, 2 standard, 3 sport, 4 ludicrous
  int fanPart = -1, fanAux = -1, fanHeatbreak = -1;    // per cent
  int wifiDbm = 0;               // 0 when not known
  int printError = 0;
  int trayNow = 255;             // 0-3 AMS slot in use, 254 external spool, 255 none
  int existBits = -1;            // which AMS slots hold a spool, -1 when not known
  float amsTemp = NAN;
  int amsHumidity = -1;          // the printer's own 1-5 level
  AmsSlot slots[4];
  AmsSlot external;
};

// Merges one status report (the printer sends partial updates) into `st`.
// Returns false if it is not a status report.
bool parsePrinterReport(const char* json, size_t len, PrinterState& st);

bool printerConfigured();

// Starts the background task, if the printer is set up in config.h.
void printerBegin();

// Latest state. Calling this tells the task the screen is open: it connects
// while the screen is in use and disconnects shortly after it is left.
PrinterState printerNow();
