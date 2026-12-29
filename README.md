# canopen-sdo

Read and write objects on a CANopen node, and drive its NMT state, in C++17 with no dependencies
beyond libstdc++.

```bash
docker build -t canopen-sdo .
docker run --rm canopen-sdo --simulate

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j && ./build/canopen-sdo --simulate
```

```
device type   0x20192
statusword    0x250
controlword   0x6 (after writing 0x6)
heartbeat ms  250
nmt state     operational
last abort    aborted: read-only object
RESULT node=5 uploads=4 downloads=2 aborts=2 nmt=1 state=operational frames=18 undelivered=0 ok=1
```

## Why this exists next to the rest

`modbus-poll` reads a PLC over Ethernet and `stepgen` plans a motor's steps. This is the fieldbus
between them: the protocol a servo drive, an IO block or a remote axis speaks in a machine, where the
identifiers are not in the payload but in the 11-bit CAN identifier, and a wrong one means a device
that simply never answers.

## What it speaks

| Object | Direction | Service |
| --- | --- | --- |
| Any object in the dictionary | read | SDO expedited upload (1, 2 or 4 bytes) |
| Any writable object | write | SDO expedited download (1, 2 or 4 bytes) |
| NMT state | write | start, stop, enter pre-operational, reset node, reset communication |
| Heartbeat | read | the state byte the node sends unsolicited |

The identifier arithmetic is the part that bites: the function code is the top four bits and the node
id the low seven, so an SDO request to node 5 is `0x605` and the answer comes back on `0x585`. NMT is
broadcast on `0x000` with the target node in the first data byte, which is why the slave here listens
on identifier 0 as well as its own.

SDO values are little-endian inside the payload, and the command byte says how many of the four data
bytes count: `0x4F` one, `0x4B` two, `0x43` four on an upload, `0x2F`, `0x2B`, `0x23` on a download.
A client that reads four bytes when the answer said one reads the object's neighbours.

Aborts are decoded, not printed as a number: `0x06020000` is "object does not exist", `0x06010002` is
"read-only object", `0x06090030` is "value range exceeded".

## Why the bus is in-process

A real build talks to `socketcan` and needs an interface, a bit rate and a device on the other end.
This repository ships a bus that delivers frames to registered nodes when it is pumped, and a slave
with a small object dictionary, so the whole path - identifier arithmetic, SDO encoding, abort codes,
NMT, heartbeat - runs in a test with no interface, no kernel module and no timing assumption.

The pump is a count, not a wall clock: a request waits a bounded number of pumps for an answer, so a
node that never answers is a timeout that is reproducible on a loaded runner instead of a flaky test.
What that model cannot show is bus timing, arbitration, bus-off recovery or real device behaviour, and
the Limits section says so rather than leaving it implied.

## Build and test

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
cd build && ctest --output-on-failure
```

The tests cover the identifier arithmetic, uploads of 1, 2 and 4 bytes, downloads into the
dictionary, an abort for a missing object, an abort for a read-only object, an abort for a value wider
than the object holds, a size the protocol does not have (refused before anything reaches the bus),
NMT start/stop/pre-operational, a command addressed to another node being ignored, the heartbeat state
byte, an absent node counted as undelivered, a node that never answers timing out, and an unknown SDO
command being refused.

## Limits

- **No CAN interface.** `--read` and `--write` parse the request and then refuse it: there is no
  `socketcan` path in this repository, so the tool cannot talk to a real device yet. Only `--simulate`
  does anything. That is written here rather than discovered by a user who assumed otherwise.
- **Expedited SDO only.** Objects up to four bytes. A larger object needs the segmented transfer with
  its toggle bit, which is not implemented.
- **No PDO, no SYNC, no EMCY handling.** Process data, synchronisation and emergency messages are all
  outside this tool. It reads and writes objects; it does not run a node.
- **One node per invocation.** No scanning, no node-id discovery, no gateway or LSS.
- **The slave is a test double.** It implements enough of the protocol to test the client and to let
  `--simulate` run the whole path in one process. It is not hardened and it is not a device to put on
  a bus.
- **No timing model.** The in-process bus delivers frames instantly and in order. Nothing here says
  anything about a real bus's latency, arbitration or error frames.
- **Nothing here has been run against a real drive.** The evidence is the test suite and the
  `--simulate` run in CI.

## Licence

MIT. See [LICENSE](LICENSE).
