# Sensor Clock Align

Line up an offline sensor log with a reference clock when the device is a
little fast or slow. Supply timestamp pairs from known shared events (for
example, markers seen on both recorders) and sensor timestamps to translate.
The utility never edits the original log, connects to a device, or contacts a service.

```sh
c++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic align.cpp -o /tmp/sensor-clock-align
/tmp/sensor-clock-align examples/sync.csv examples/events.csv 50
python3 test.py /tmp/sensor-clock-align
```

The synthetic demo estimates +100 ppm drift and a 2,500 tick starting offset.
Its middle sync marker has a residual of +40 ticks. The first event can be
interpolated; the second is extrapolated and makes the command exit 1.

## Data contract

Use exact CSV headers: `sensor_tick,reference_tick` for matched markers and
`sensor_tick` for events. Use plain nonnegative integer ticks in the **same unit**
on both clocks. Choose a shared or documented local origin to fit the accepted
range, 0 through 10¹² ticks. Inputs accept LF or CRLF; quoted fields, blank rows,
and spaces are rejected. Up to one million rows per file are accepted. At least
two sync pairs are needed, with both columns strictly increasing. Capture
resets/discontinuities as separate runs rather than joining them into one file.

The first and last markers define an affine mapping using an integer ratio.
Rates must be within 0.5× to 2×. Conversion rounds to the nearest reference
tick, ties away from the first reference marker. It can produce negative
estimates when extrapolating before that marker. Displayed drift in ppm is
rounded for readability only. Interior markers do not affect the model: their
signed residuals are reported as observed reference minus estimate. The
largest absolute residual is compared with your final CLI argument.

An interior residual is evidence against the simple model, **not** a
statistical confidence interval or a bound on any other event. Two markers
alone leave the model unvalidated, and extrapolation always gets its own
warning. Use more markers around the area of interest and calibrate stable
segments separately. This is intended for offline log analysis, not
safety-critical timing or device clock adjustment.

Exit codes: 0 = all events inside calibrated range and an interior residual
check passes; 1 = extrapolation, no interior evidence or residual above
threshold; 2 = invalid input or failed read.
