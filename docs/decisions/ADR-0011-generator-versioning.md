# ADR-0011 · Generator versions and reference outputs

Status — Proposed for F4 review.

Context — A change can produce the same new bytes on every platform and still invalidate saved worlds.

Decision — Check canonical output against other builds and committed per-version files. Version zero may evolve with review. Record the reason and version decision in every golden-changing pull request. Once released, any output-changing revision requires a generator version bump. Preserve supported older references.

Consequences — The library release number can change independently. Unexplained differences block merging. Adding coverage alone does not change the generated world. Review any baseline update independently of the code producing it.
