# SCD41 functional audit

**One open finding, medium severity.** The December 25, 2026 audit covered
[`b8e5d18`](https://github.com/janhavelka/SCD41/tree/b8e5d18b742deb35bedd94a21eeccca35b093f9b).
The December 27 recheck used [`f2d7a33`](https://github.com/janhavelka/SCD41/tree/f2d7a33fd5a16d1469a9f5788eb3fdccd121430b).
Both revisions have identical driver, adapter and test code.

## 1. Rounding down to milliseconds can shorten a sensor wait

The driver can call the transport almost 1 ms early when the owner polls
on the first eligible tick. This can consume nearly the entire wait before
a short response read. A sensor still processing the command could reject
the read. The host test measured callback times only. It establishes
neither the interval on the bus nor a failure rate on either board.

### Reproduction

Use the default 30 ms power-up delay and one callback per poll. Track time
in microseconds, passing `uint32_t(us / 1000)` to both owner and transport
APIs. Admit `ATTACH` at 999 µs. Poll at the start of each eligible
millisecond and have each simulated transfer take 999 µs. Return an expected
wake NACK, successful writes and a CRC-valid serial response.

| From | To | Scheduled wait | Elapsed before callback |
| --- | --- | ---: | ---: |
| Admission at 0.999 ms | Wake at 30 ms | 30 ms | 29.001 ms |
| Wake completion at 30.999 ms | Stop at 60 ms | 30 ms | 29.001 ms |
| Stop completion at 60.999 ms | Serial command at 560 ms | 500 ms | 499.001 ms |
| Serial command completion at 560.999 ms | Response read at 561 ms | 1 ms | 0.001 ms |
| Response completion at 561.999 ms | Variant command at 562 ms | 1 ms | 0.001 ms |

With admission and completions aligned to whole milliseconds, the probe
observed the full waits. Scheduling the serial read at the 32-bit clock
wrap reproduced the 1 µs interval. All 76 native tests passed.
Their integer clock tests cannot distinguish 560.000 from 560.999 ms.

### Which claims hold

- **Response read and stop settle.** The [SCD4x datasheet v1.7](reference/vendor/SCD41_datasheet.pdf)
  (April 2025, §3.4 and Tables 9, 12 and 27) requires waiting for command
  execution before reading or issuing the next command. The driver cannot
  guarantee those intervals with the clock above. Controller latency and
  owner scheduling can extend the physical interval.
- **Power-up.** Table 7 and §3.1 allow up to 30 ms from the supply threshold
  to readiness. The probe confirms a short delay from admission. It did
  not measure when the rail reached that threshold.
- **Spacing after a read.** The general [1 ms spacing rule](reference/scd41-protocol.md#timing-rules)
  is driver policy. The datasheet gives execution times for specific
  commands and specifies no general 1 ms idle time.
- **Cancellation.** The probe cancelled immediately after the stop write
  and took the result. The driver accepted a new `ATTACH` 499.001 ms
  after the write completed. The retained gate uses the same rounding.
  Admission performs zero I2C and the new attach has its own power-up delay.
- **Scheduling hint.** With budget one, the serial response returned
  `nextDueMs = 561` while `nextSafeCommandMs = 562`. Polling again at tick
  561 used zero callbacks and returned 562. The extra poll is harmless.

### Cause and regression criteria

[`_beginOperation()`](../src/SCD41.cpp#L839) and
[`_stepAttach()`](../src/SCD41.cpp#L911)
add the nominal delay to the integer start or completion time.
[`_attemptTransfer()`](../src/SCD41.cpp#L2000) does the same for the retained
gate. The [ESP-IDF adapter](../examples/idf/basic/main/IdfI2cTransport.cpp#L17)
truncates microseconds. The [Arduino adapter](../examples/common/I2cTransport.h#L35)
uses `millis()`. Both expose only whole milliseconds.

Account for clock resolution in phase waits and the retained gate together.
Keep the owner's absolute deadline unchanged and review `limits(kind).maxWaitMs`
and example budgets if extra ticks are needed. Check elapsed time with an
independent microsecond clock at aligned and fractional boundaries, across
wrap and after cancellation. Verify that early polls use zero callbacks.
