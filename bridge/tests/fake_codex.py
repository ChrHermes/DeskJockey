#!/usr/bin/env python3
"""Synthetic stdio process. No network, no accounts."""

import json
import os
import sys
from pathlib import Path

if "--version" in sys.argv:
    print("codex-cli 0.179.0")
    sys.exit()
authenticated = True  # purely synthetic
for line in sys.stdin:
    m = json.loads(line)
    method = m["method"]
    p = m.get("params", {})
    if method == "initialized":
        continue
    if p.get("test") == "die":
        sys.exit(1)
    if p.get("test") == "malformed":
        print("{broken", flush=True)
        continue
    if p.get("test") == "timeout":
        continue
    if p.get("test") == "notify":
        print(
            json.dumps({"method": "account/rateLimits/updated", "params": {}}),
            flush=True,
        )
    if p.get("test") in ("rate", "reauth"):
        print(
            json.dumps(
                {
                    "id": m["id"],
                    "error": {
                        "code": 429 if p["test"] == "rate" else 401,
                        "message": "SECRET",
                        "data": {"retryAfterSeconds": 2},
                    },
                }
            ),
            flush=True,
        )
        continue
    result = {}
    if method == "account/read":
        result = {
            "requiresOpenaiAuth": True,
            "account": {
                "type": "chatgpt",
                "email": "NEVER-EXPOSE-EMAIL",
                "planType": "plus",
            }
            if authenticated
            else None,
        }
    if (
        method == "account/rateLimits/read"
        and not (Path(os.environ["CODEX_HOME"]) / "fake-invalid-schema").exists()
    ):
        result = {
            "rateLimits": {
                "limitId": "codex",
                "primary": {
                    "windowDurationMins": 300,
                    "usedPercent": 13,
                    "resetsAt": 1797609600,
                },
                "secondary": {"windowDurationMins": 10080, "usedPercent": 59},
                "credits": {
                    "hasCredits": True,
                    "unlimited": False,
                    "balance": "125.50",
                },
            },
            "rateLimitResetCredits": {
                "availableCount": 1,
                "credits": [
                    {
                        "id": "NEVER-EXPOSE-RESET-ID",
                        "status": "available",
                        "resetType": "codexRateLimits",
                        "grantedAt": 1797595200,
                        "expiresAt": 1798048800,
                    }
                ],
            },
        }
    if method == "account/login/start":
        result = {
            "type": "chatgptDeviceCode",
            "loginId": "synthetic",
            "verificationUrl": "https://example.invalid",
            "userCode": "SYNTHETIC",
        }
        authenticated = p.get("outcome", "success") == "success"
    if method == "account/logout":
        authenticated = False
    print(json.dumps({"id": m["id"], "result": result}), flush=True)
    if method == "account/login/start":
        print(
            json.dumps(
                {
                    "method": "account/login/completed",
                    "params": {
                        "loginId": "synthetic",
                        "success": authenticated,
                        "error": None if authenticated else "synthetic failure",
                    },
                }
            ),
            flush=True,
        )
