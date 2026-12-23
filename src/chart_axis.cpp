#include "chart_axis.h"
#include <math.h>

AxisScale axisScale(float span) {
  if (span > 12)
    return {ceilf(span / 10), 1, 0};
  if (span >= 1)
    return {0.5f, 2, 0};
  // Prices in EUR often differ by less than 0.1 during a day.
  constexpr float kFineSteps[] = {0.2f, 0.1f, 0.05f, 0.02f};
  for (float step : kFineSteps) {
    if (span >= 2.5f * step)
      return {step, 1, 2};
  }
  return {0.01f, 1, 2};
}
