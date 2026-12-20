FROM node:22.14.0-bookworm-slim AS codex
WORKDIR /tools
COPY tools/package*.json ./
RUN npm ci --omit=dev
FROM python:3.12.6-slim-bookworm
ENV PYTHONDONTWRITEBYTECODE=1 PYTHONUNBUFFERED=1 DJ_CODEX_BIN=/tools/node_modules/.bin/codex DJ_CODEX_HOME=/auth/work DJ_TOKEN_FILE=/run/secrets/device-token
RUN groupadd -g 10001 deskjockey && useradd -u 10001 -g 10001 -m deskjockey
COPY --from=codex /tools /tools
# npm's executable is a Node wrapper, requiring the pinned Node runtime.
COPY --from=codex /usr/local/bin/node /usr/local/bin/node
WORKDIR /project
COPY contracts /project/contracts
COPY bridge /project/bridge
COPY bridge/requirements.lock /tmp/requirements.lock
RUN pip install --no-cache-dir -r /tmp/requirements.lock && pip install --no-deps /project/bridge && mkdir /auth && chown 10001:10001 /auth
USER 10001:10001
WORKDIR /project/bridge
EXPOSE 8742
HEALTHCHECK --interval=30s --timeout=3s CMD ["python", "-c", "import urllib.request; urllib.request.urlopen('http://127.0.0.1:8742/healthz',timeout=2)"]
CMD ["uvicorn", "app.main:create_app", "--factory", "--host", "0.0.0.0", "--port", "8742", "--no-access-log"]
