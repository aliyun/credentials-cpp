# Changelog

## 0.1.2 - 2026-12-14

- Add an optional `credentialPath` field to credential results describing the ordered credential source, actions and final type in the same snapshot as the credential material.
- Support Alibaba Cloud CLI shared CloudSSO sessions.
- Fix STS role assumption requests (`RamRoleArn` and `OIDCRoleArn`) to explicitly request JSON responses, and accept successful `RamRoleArn` responses that omit the `Code` field.
- Preserve existing provider ABI and default credential resolution behavior.

## 0.1.1 - 2026-08-18

- Fix ECS RAM Role: fall back to IMDSv1 when IMDSv2 token succeeds but later metadata requests fail.
- Fix CLIProfile: map CLI mode to credential type.

## 0.1.0

- Initial version.
