# PLAN-JUC-003: Phase 2 — Framework (`xpl_framework`, port of MidiApp.MidiController)

### TASK-JUC-030: `AbstractParameter`
- **Tier**: M
- **Description**: `AbstractParameter` (quantize/clamp/changed/clone, thread-safe)
- **Requirement and ADR refs**: RQ-FMW-001..003

### TASK-JUC-031: `AbstractTone`
- **Tier**: M
- **Description**: `AbstractTone` (ordered parameter map, channel, randomize, morph)
- **Requirement and ADR refs**: RQ-FMW-010..012

### TASK-JUC-032: `DualDictionary`
- **Tier**: M
- **Description**: `DualDictionary` (name⇄CC), `ToneReader/Writer` interfaces
- **Requirement and ADR refs**: RQ-FMW-032, RQ-FMW-020

### TASK-JUC-033: `AbstractController` core
- **Tier**: L
- **Description**: `AbstractController` core: tone ownership, Start/Stop, SetParameter, devices by name via backend, transmit delay
- **Requirement and ADR refs**: RQ-FMW-030..034

### TASK-JUC-034: Transmit worker
- **Tier**: L
- **Description**: Transmit worker (jthread + cv per ADR-JUC-005) with mock-backend pacing tests
- **Requirement and ADR refs**: RQ-FMW-040..042, RQ-NFR-001

### TASK-JUC-035: Automation input behavior
- **Tier**: L
- **Description**: Automation input behavior (CC scaling, disable-one-CC, forwarding) + events via `EventDispatcher`
- **Requirement and ADR refs**: RQ-FMW-050..052, 060..061, RQ-FMW-033

### TASK-JUC-036: Framework services
- **Tier**: M
- **Description**: Services: logger, bug-report payload, single-instance guard
- **Requirement and ADR refs**: RQ-FMW-070..072, RQ-NFR-008
