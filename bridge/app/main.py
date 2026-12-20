import os
import secrets
from contextlib import asynccontextmanager
from fastapi import Depends, FastAPI, Header, HTTPException, Response
from app.providers.mock import MockProvider
from app.providers.codex import CodexProvider
from app.providers.rpc import Rpc
from app.service import Cache


def create_app(provider=None, tokens=None):
    if provider is None:
        mode = os.getenv("DJ_PROVIDER", "mock")
        if mode not in ("mock", "live"):
            raise ValueError("DJ_PROVIDER: mock oder live")
        provider = (
            MockProvider(os.getenv("DJ_ACCOUNT_LABEL", "Arbeit"))
            if mode == "mock"
            else CodexProvider(
                Rpc(
                    os.getenv("DJ_CODEX_BIN", "codex"),
                    os.getenv("DJ_CODEX_HOME", "~/.deskjockey-auth/work"),
                ),
                os.getenv("DJ_ACCOUNT_LABEL", "Arbeit"),
            )
        )
    if tokens is None:
        token_file = os.environ.get("DJ_TOKEN_FILE")
        tokens = [line.strip() for line in open(token_file)] if token_file else []
    tokens = [t for t in tokens if len(t) >= 32]
    if not tokens:
        raise ValueError(
            "DJ_TOKEN_FILE mit individuellem Secret (mind. 32 Zeichen) erforderlich"
        )
    cache = Cache(provider, os.getenv("DJ_ACCOUNT_LABEL", "Arbeit"))

    @asynccontextmanager
    async def lifespan(app):
        await cache.start()
        yield
        await cache.close()

    app = FastAPI(
        title="DeskJockey Bridge",
        docs_url=None,
        redoc_url=None,
        openapi_url=None,
        lifespan=lifespan,
    )
    app.state.cache = cache

    def auth(authorization: str = Header(default="")):
        if not any(
            secrets.compare_digest(authorization.encode(), ("Bearer " + t).encode())
            for t in tokens
        ):
            raise HTTPException(401, "Geraeteauthentifizierung erforderlich")

    @app.get("/healthz")
    async def health():
        return {"status": "ok"}

    @app.get("/api/v1/snapshot", dependencies=[Depends(auth)])
    async def snapshot():
        body = cache.read().model_dump_json().encode()
        if len(body) > 8192:
            raise HTTPException(503, "Snapshot zu gross")
        return Response(
            body, media_type="application/json", headers={"Cache-Control": "no-store"}
        )

    @app.post("/api/v1/refresh", dependencies=[Depends(auth)], status_code=202)
    async def refresh():
        if not cache.request_refresh():
            raise HTTPException(429, "Bitte warten", headers={"Retry-After": "10"})
        return {"queued": True}

    return app
