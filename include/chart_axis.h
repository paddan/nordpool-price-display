#pragma once

struct AxisScale {
  float tickStep;
  int ticksPerLabel;
  int decimals;
};

// Chooses ticks and labels for a price axis from the difference between its ends.
AxisScale axisScale(float span);
