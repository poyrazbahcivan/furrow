# Security policy

Furrow controls a machine with a blade, so security bugs can be safety bugs.

## Reporting

Please report vulnerabilities privately through GitHub's "Report a vulnerability" button on the
Security tab of this repository. Do not open a public issue for anything that could let someone
start, steer or keep a mower running against its operator.

Useful reports name the component (remote radio protocol, ops console API, OTA update path,
safety supervisor firmware), the version or commit, and the steps to reproduce.

## Scope and design

The threat model is in [docs/safety/threat-model.md](docs/safety/threat-model.md). In short:
arming and the e-stop are physical and cannot be triggered over Wi-Fi; remote frames are
authenticated with SipHash-2-4 and replay-protected across restarts; OTA updates need a token and
an ECDSA P-256 signature and are refused while mowing. Secure boot and anti-rollback are not yet
enabled; that is a known gap, not a finding.

## Supported versions

Only the latest commit on `main` is supported while the project is pre-release.
