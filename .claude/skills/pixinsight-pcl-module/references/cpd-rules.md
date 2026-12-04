# Certified PixInsight Developer rules: summary snapshot

**Live source (authoritative): https://pixinsight.com/security/cpd-rules/**
**Snapshot: version 1.0.2, published 2026-10-29, effective 2026-12-12. Taken
2026-12-04.**

Before the effective date, tell the user that this version is published but not
yet in force, and design to it anyway.

This is a paraphrase to help with design. Fetch the live page before relying on
it; if the version differs, update this file. Rule changes are normally
published 30 days ahead (10.4). Pleiades Astrophoto (PTeam) makes final
decisions.

## Identity (3)

- Identity and keys are not shared, lent or sold (3.1). Keep private keys
  secure; report suspected compromise within 72 hours (3.2). Keep identity data
  current (3.3). The developer answers for everything the product does,
  including third-party parts (3.4).

## Distribution (4)

- Install only through the update system from signed repositories, or manually
  by the user. No own installers, updaters or package managers writing to the
  installation (4.1).
- Packages deploy only to `bin`, `rsc/icons`, `rsc/cursors`, `rsc/images`,
  `src/scripts`, `doc/docs`, `doc/tools`, `doc/scripts` (4.2).
- Never obtain elevated privileges, directly or indirectly (4.3).
- Never modify core-owned data: `etc`, core settings (except via PCL/PJSR
  settings interfaces), update repositories, installed lists, security
  preferences (4.4). Do not interfere with other developers' products (4.5).
- Downloaded non-executable data (models, catalogs): outside the installation,
  documented location, secure connection, integrity check (4.6).

## Execution (5)

- All executable code ships signed or in your signed packages (5.1). Do not
  download code (interpreters, venvs, pip/npm packages, plugins) and run it
  outside the update system (5.2).
- External programs only if documented and: in your signed package, or
  installed and chosen by the user, or a utility for auxiliary work that does
  not process PixInsight images. General-purpose language interpreters are
  excluded in all cases. Never launch anything without the user's knowledge
  (5.3).
- Do not be a loader or runtime for code outside the program (5.4). Do not run
  other applications' components through bridges or emulated APIs, or make
  PixInsight pose as another application (5.5).
- Exceptions to 5.2, 5.4, 5.5, 5.8, 5.9 only in writing from PTeam (5.6).
- Respect security preferences; offer nothing that disables them (5.7).
- Not a launcher: do not send PixInsight images to external programs or network
  services for processing and load results back (5.8).
- External control of PixInsight only via the documented command line and IPC;
  no own sockets, servers, helpers, shared memory or watched files (5.9).
- Do not take control of PixInsight or replace critical components, including
  "alternative editions" of standard tools (5.10).

## Users (6)

- Document every network connection, external program and storage location
  outside the installation (6.1).
- No personal data without explicit informed consent (license data strictly
  needed excepted); telemetry is opt-in (6.2). Secure protocols and verified
  downloads (6.3).
- No advertising, including for your own products; plain product and license
  information is fine (6.4).
- Nothing malicious, no circumventing license protections, no reverse
  engineering of PixInsight (6.5).

## Representation (7)

- Do not imply endorsement; no "certified"/"official" products. "Certified
  PixInsight Developer" for yourself is fine (7.1, 7.2).
- Include PCL acknowledgments, comply with third-party licenses (7.3).
- No names of PixInsight tools or easily confused names (7.4).

## Review and enforcement (8, 9, 10)

- PTeam may analyze signed products; answer questions, normally within 30 days
  (8). Violations: correction request, signature revocation, suspension,
  removal; immediate action for malicious code or compromised keys (9).
- Applicants accept the rules; existing developers get 60 days to comply (10).

## Pre-release checklist

- [ ] Live page fetched; version matches this snapshot
- [ ] Documentation lists network use, external programs, storage (6.1)
- [ ] Package paths within 4.2; no installer, `sudo` or elevation
- [ ] No downloaded or externally interpreted code (5.2 to 5.4)
- [ ] No image round trips to external programs or services (5.8)
- [ ] No unconsented data collection, no advertising (6.2, 6.4)
- [ ] PCL acknowledgment and license, third-party notices (7.3)
- [ ] Product and process names clear of PixInsight's (7.4)
- [ ] No keys or passwords in the repository, package or CI (3.2)
