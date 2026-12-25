# Liman Paws

A cozy Unreal Engine 5.9 game about a stray cat in a Turkish harbor town. Free, for the author and friends.
The repository is public.

- Design: `docs/superpowers/specs/2026-12-23-liman-paws-design.md`
- Current plan: newest file in `docs/superpowers/plans/`
- Order of work: `docs/roadmap.md`

## Always

- Use only features built into Unreal. No third-party assets, plugins, libraries or samples.
- Never commit secrets, personal details, or paths from one person's computer.
- Commit and push after every finished task, with the tests passing that `.claude/rules/testing.md` asks for.
- Heavy tests (pictures and speed) run only when the author asks, or when you specifically suspect that your change affects them.
- Commits use the GitHub no-reply address. Check `git config user.email` before the first commit on a new clone.
- Tests come first for rules and logic. Movement feel and looks are judged by the author playing.

## Rules by topic

- `.claude/rules/licensing.md`: what may enter this repository
- `.claude/rules/assets.md`: how assets are made and stored
- `.claude/rules/architecture.md`: how systems talk to each other
- `.claude/rules/naming.md`: names and folders
- `.claude/rules/testing.md`: which tests to run, and when
