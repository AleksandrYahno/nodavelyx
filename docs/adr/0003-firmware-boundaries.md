# ADR 0003: Firmware module boundaries

Status: Superseded by ADR 0004
Date: 2026-12-28

## Context

An embedded project accumulates board details, drivers, and application behavior. Splitting those into components before any of them exist adds indirection without a caller.

## Decision

`firmware/main/app_main.c` is the composition root and, for now, the whole application. It may log and handle startup errors. It does not configure pins, start Wi-Fi or Bluetooth, or create background work.

A new component is added only when a responsibility is already present and should be compiled separately. Likely future boundaries are board support, drivers, services, connectivity, and portable application logic. Hardware facts stay in board support. Portable logic does not include pin numbers. Component dependencies are written in CMake and must remain acyclic.

Flash size and the module name are not encoded in `sdkconfig.defaults`. The chip target `esp32` is.

## Consequences

The first features will land in `main/` until a split pays for itself. Reviewers should reject new components that contain a single unused interface. They should also reject board pin numbers inside code that is meant to move with the product.
