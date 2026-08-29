# Security Policy

## Supported versions

| Version | Supported |
| --- | --- |
| 1.4.x | Yes |
| Earlier private builds | No |

## Reporting a vulnerability

Please use GitHub Private Vulnerability Reporting for this repository when it is
available. Do not post exploit details, private session records, user prompts,
credentials, or personal paths in a public issue.

If private reporting is unavailable, open a public issue that asks the maintainers
for a private contact channel without including technical details of the
vulnerability.

Useful non-sensitive information includes:

- affected version;
- Windows version and architecture;
- the security boundary involved; and
- whether the issue is reproducible with synthetic data.

## Security model

Codex Task Light is designed to:

- run without administrator privileges;
- read only newly appended Codex session lifecycle records;
- avoid reading project files;
- perform no network requests;
- reject remote named-pipe clients;
- accept fixed-size status packets only; and
- avoid exposing any command-execution interface.

The program is not a security boundary for Codex itself. Only run binaries obtained
from this repository's Releases page or binaries you build from reviewed source.
