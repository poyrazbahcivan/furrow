# Ground station

`furrow_logger.py` records every telemetry frame the kit streams (10 Hz) into SQLite and exports
runs as CSV. It joins the mower's Wi-Fi like the ops console, subscribes with the kit's access
token and only listens; it never sends commands. Standard library only.

```sh
FURROW_TOKEN=<token> python3 ground/furrow_logger.py record --host 192.168.4.1
python3 ground/furrow_logger.py runs
python3 ground/furrow_logger.py export 1 > run1.csv
python3 ground/furrow_logger.py selftest      # against an in-process fake kit
```

Columns follow the telemetry JSON (`firmware/app-esp32s3/src/net.cpp`): pose and its sigma,
speed, steering, pedal, cross-track error, fence distance, GNSS fix and sigma, supervisor state,
cause and output bits, supply voltage, remote and correction age, control loop time. Field runs
recorded this way become `data/field-*` in the same layout as the simulation dataset.

The kit's access point allows two stations: the ops console and the logger.
