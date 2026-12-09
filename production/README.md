# Production

Production artifacts live here. Nothing in this folder should duplicate design docs.

- `ROADMAP.md` — active phases, milestones, gates, and next sprints
- `BACKLOG.md` — prioritized, executable work list (gap register holds technical detail)
- `KANBAN.md` — sprint board, capacity model, and complete sprint assignment
- `sprints/` — sprint plans and sprint reviews (`/sprint-plan`)
- `milestones/` — milestone definitions and reviews (`/milestone-review`)
- `releases/` — release checklists, launch checklists, patch notes (`/release-checklist`,
  `/launch-checklist`, `/patch-notes`)
- `session-state/` — ephemeral agent checkpoints (gitignored)
- `session-logs/` — ephemeral session audit trail (gitignored)

Active plan: `ROADMAP.md` + `BACKLOG.md` + `KANBAN.md`. Historical sprint files are kept for
evidence and must not be treated as the current plan. Use `/estimate`, `/retrospective`,
`/scope-check`, and `/gate-check` to keep the plan honest.
