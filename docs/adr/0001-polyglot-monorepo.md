# ADR 0001: Polyglot monorepo

Status: Accepted
Date: 2026-12-28

## Context

Nodavelyx is intended to hold firmware, backend, web, hardware documentation, and device contracts. Those parts use different toolchains. Creating every directory at the start would imply structure that has no build and no owner.

## Decision

Keep one repository. Give each implemented domain its own build and directory. Add a domain when its first real code arrives. Firmware is the only domain in the tree.

## Consequences

Cross-domain contracts will live in the repository once two domains exist. Until then, there is no shared package, code generator, or top-level build orchestrator. Contributors clone one repository and build `firmware/` with ESP-IDF.
