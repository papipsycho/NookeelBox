#pragma once

#include <Arduino.h>

class HardwareTest
{
public:
  // Full wiring check for assembly. Blocks until finished.
  static void runInteractive();

private:
  static bool testSdCard(String &detail);
  static bool testSw520(String &detail);
  static bool testAudio(String &detail);
  static bool testWifi(String &detail);
  static void printLine(const char *label, bool passed, const String &detail);
  static void printHeader();
  static void printFooter(int passedCount, int totalCount);
};
