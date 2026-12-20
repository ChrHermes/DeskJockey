"""Read-only mapping of the generated Codex 0.179.0 protocol."""

from decimal import Decimal, InvalidOperation
import math
from app.models import Codex, Window, Credits, Resets, ResetItem


def timestamp(v):
    return v if type(v) is int and v >= 0 else None


def credits(raw):
    unknown = Credits()
    if not isinstance(raw, dict):
        return unknown
    has, unlimited, balance = (
        raw.get("hasCredits"),
        raw.get("unlimited"),
        raw.get("balance"),
    )
    if type(has) is not bool or type(unlimited) is not bool:
        return unknown
    if unlimited:
        return Credits(state="unlimited")
    if balance is not None:
        try:
            value = Decimal(balance)
        except (InvalidOperation, ValueError, TypeError):
            return unknown
        if (
            not value.is_finite()
            or value < 0
            or len(str(balance)) > 96
            or (value > 0) != has
        ):
            return unknown
        return Credits(
            state="available" if value > 0 else "empty", balance=str(balance)
        )
    return Credits(state="available" if has else "unavailable")


def resets(raw, limit=12):
    if not isinstance(raw, dict):
        return Resets()
    count = raw.get("availableCount")
    if type(count) is not int or count < 0:
        count = None
    rows = raw.get("credits")
    available = [
        r
        for r in rows or []
        if isinstance(r, dict)
        and r.get("status") == "available"
        and r.get("resetType") == "codexRateLimits"
    ]
    items = [
        ResetItem(
            title=str(r["title"])[:64] if r.get("title") else None,
            expires_at=timestamp(r.get("expiresAt")),
        )
        for r in available
    ]
    items.sort(key=lambda i: (i.expires_at is None, i.expires_at or 0))
    complete = (
        count is not None
        and count == len(items)
        and len(items) <= limit
        and all(i.expires_at is not None for i in items)
        and (rows is not None or count == 0)
    )
    known = [i.expires_at for i in items if i.expires_at is not None]
    return Resets(
        available_count=count,
        details_complete=complete,
        next_known_expiry_at=min(known) if known else None,
        items=items[:limit],
    )


def map_limits(raw):
    buckets = raw.get("rateLimitsByLimitId") or {}
    bucket = buckets.get("codex")
    fallback = raw.get("rateLimits") or {}
    if bucket is None and fallback.get("limitId") in (None, "codex"):
        bucket = fallback
    bucket = bucket or {}
    windows = {}
    for key in ("primary", "secondary"):
        row = bucket.get(key) or {}
        target = {300: "five_hour", 10080: "weekly"}.get(row.get("windowDurationMins"))
        if target:
            used = row.get("usedPercent")
            remaining = (
                100 - used
                if type(used) in (float, int)
                and math.isfinite(used)
                and 0 <= used <= 100
                else None
            )
            windows[target] = Window(
                remaining_percent=remaining, reset_at=timestamp(row.get("resetsAt"))
            )
    return Codex(
        **windows,
        credits=credits(bucket.get("credits")),
        banked_resets=resets(raw.get("rateLimitResetCredits")),
        limit_status=bucket.get("rateLimitReachedType"),
        spend_control_reached=bucket.get("spendControlReached"),
        ordinary_usage_allowed=raw.get("ordinaryUsageAllowed"),
    )
