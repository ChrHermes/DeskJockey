from typing import Literal
from pydantic import BaseModel, ConfigDict, Field


class DTO(BaseModel):
    model_config = ConfigDict(extra="ignore", allow_inf_nan=False)


class Window(DTO):
    remaining_percent: float | None = Field(default=None, ge=0, le=100)
    reset_at: int | None = None


class Credits(DTO):
    state: Literal["available", "empty", "unlimited", "unavailable", "unknown"] = (
        "unknown"
    )
    balance: str | None = Field(default=None, max_length=96)


class ResetItem(DTO):
    title: str | None = Field(default=None, max_length=64)
    expires_at: int | None = None


class Resets(DTO):
    available_count: int | None = Field(default=None, ge=0)
    details_complete: bool = False
    next_known_expiry_at: int | None = None
    items: list[ResetItem] = Field(default_factory=list, max_length=12)


class Codex(DTO):
    five_hour: Window | None = None
    weekly: Window | None = None
    credits: Credits = Field(default_factory=Credits)
    banked_resets: Resets = Field(default_factory=Resets)
    limit_status: str | None = Field(default=None, max_length=64)
    spend_control_reached: bool | None = None
    ordinary_usage_allowed: bool | None = None


class Account(DTO):
    id: str = Field(default="work", max_length=32)
    label: str = Field(default="Arbeit", max_length=32)
    plan: str | None = Field(default=None, max_length=48)


class Connection(DTO):
    state: Literal["ok", "stale", "offline", "auth_required", "loading", "error"] = (
        "loading"
    )
    fetched_at: int | None = None


class CalendarEvent(DTO):
    start_at: int
    end_at: int
    title: str | None = Field(default=None, max_length=96)


class Calendar(DTO):
    state: Literal["disabled", "ok", "stale", "auth_required", "error"] = "disabled"
    events: list[CalendarEvent] = Field(default_factory=list, max_length=3)


class Snapshot(DTO):
    schema_version: Literal[1] = 1
    source: Literal["live", "mock"]
    account: Account = Field(default_factory=Account)
    connection: Connection = Field(default_factory=Connection)
    codex: Codex | None = None
    calendar: Calendar = Field(default_factory=Calendar)
