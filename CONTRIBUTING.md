# Contributing

Thanks for your interest.

This project is intentionally small and mostly complete. Contributions are still welcome, but the acceptance bar is high and scope is limited.

## What Is Likely To Be Accepted

- clear bug fixes
- test improvements
- documentation corrections
- portability fixes that do not change behavior

## What Is Usually Out Of Scope

- large refactors
- new parser features
- API redesign
- style-only changes

## Before Opening A PR

1. Open an issue first for non-trivial changes.
2. Keep changes focused and minimal.
3. Add or update tests for behavior changes.
4. Run:

```bash
./scripts/lint.sh
./scripts/test.sh
```

## Coding Notes

- Use C11.
- Keep public API changes very rare.
- Prefer readability over cleverness.

## Review Expectations

- Response time is best effort.
- Some PRs may be closed even if technically correct when outside project scope.
