import math
import pytest
from app.providers.mapping import credits, resets, map_limits


@pytest.mark.parametrize(
    "used,expected",
    [
        (13, 87),
        (0, 100),
        (100, 0),
        (99.7, pytest.approx(0.3)),
        (-1, None),
        (101, None),
        (float("nan"), None),
        (None, None),
    ],
)
def test_remaining(used, expected):
    s = map_limits(
        {
            "rateLimits": {
                "primary": {
                    "windowDurationMins": 300,
                    "usedPercent": used,
                    "resetsAt": 1,
                }
            }
        }
    )
    assert s.five_hour.remaining_percent == expected
    assert s.five_hour.reset_at == 1  # elapsed reset never invents 100%


def test_windows_and_buckets():
    assert map_limits({}).five_hour is None
    assert map_limits({"rateLimits": {"primary": {"usedPercent": 5}}}).five_hour is None
    assert (
        map_limits(
            {
                "rateLimits": {
                    "limitId": "other",
                    "primary": {"windowDurationMins": 300, "usedPercent": 13},
                }
            }
        ).five_hour
        is None
    )
    s = map_limits(
        {
            "rateLimitsByLimitId": {
                "codex": {
                    "primary": {"windowDurationMins": 10080, "usedPercent": 59},
                    "secondary": {"windowDurationMins": 300, "usedPercent": 13},
                }
            }
        }
    )
    assert s.weekly.remaining_percent == 41 and s.five_hour.remaining_percent == 87


@pytest.mark.parametrize(
    "raw,state,balance",
    [
        (
            {"hasCredits": True, "unlimited": False, "balance": "125.50"},
            "available",
            "125.50",
        ),
        ({"hasCredits": False, "unlimited": False, "balance": "0"}, "empty", "0"),
        ({"hasCredits": True, "unlimited": True}, "unlimited", None),
        ({"hasCredits": True, "unlimited": False}, "available", None),
        ({"hasCredits": False, "unlimited": False}, "unavailable", None),
        (None, "unknown", None),
        ({"hasCredits": False, "unlimited": False, "balance": "10"}, "unknown", None),
        ({"hasCredits": True, "unlimited": False, "balance": "0"}, "unknown", None),
        ({"hasCredits": True, "unlimited": False, "balance": "NaN"}, "unknown", None),
        ({"hasCredits": True, "unlimited": False, "balance": "-1"}, "unknown", None),
    ],
)
def test_credits(raw, state, balance):
    assert credits(raw).model_dump() == {"state": state, "balance": balance}


def row(expiry=100, status="available", kind="codexRateLimits"):
    return {
        "id": "NEVER-EXPOSE-THIS",
        "status": status,
        "resetType": kind,
        "title": "Reset",
        "expiresAt": expiry,
    }


@pytest.mark.parametrize(
    "raw,count,complete,expiry,length",
    [
        (None, None, False, None, 0),
        ({"availableCount": 0}, 0, True, None, 0),
        ({"availableCount": 1, "credits": [row()]}, 1, True, 100, 1),
        ({"availableCount": 2, "credits": [row(300), row(100)]}, 2, True, 100, 2),
        ({"availableCount": 2, "credits": None}, 2, False, None, 0),
        ({"availableCount": 2, "credits": []}, 2, False, None, 0),
        ({"availableCount": 2, "credits": [row()]}, 2, False, 100, 1),
        ({"availableCount": 1, "credits": [row(None)]}, 1, False, None, 1),
        (
            {
                "availableCount": 1,
                "credits": [
                    row(),
                    row(200, "redeemed"),
                    row(1, "unknown"),
                    row(1, "available", "unknown"),
                ],
            },
            1,
            True,
            100,
            1,
        ),
        (
            {"availableCount": 13, "credits": [row(i) for i in range(13)]},
            13,
            False,
            0,
            12,
        ),
        ({"availableCount": -1}, None, False, None, 0),
    ],
)
def test_resets(raw, count, complete, expiry, length):
    r = resets(raw)
    assert (
        r.available_count,
        r.details_complete,
        r.next_known_expiry_at,
        len(r.items),
    ) == (count, complete, expiry, length)
    assert "NEVER-EXPOSE" not in r.model_dump_json()
    known = [i.expires_at for i in r.items if i.expires_at is not None]
    assert known == sorted(known)
