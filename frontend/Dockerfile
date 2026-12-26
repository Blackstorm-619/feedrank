# syntax=docker/dockerfile:1

# ---------- Build stage: install, test, typecheck, bundle ----------
FROM node:24-alpine AS build

WORKDIR /app
COPY package.json package-lock.json ./
RUN npm ci --no-audit --no-fund

COPY . .
# Unit tests and typecheck gate the image, like ctest does for the backend.
RUN npm test && npm run build

# ---------- Runtime stage: static files behind non-root nginx ----------
FROM nginxinc/nginx-unprivileged:stable-alpine AS runtime

# Rendered by the image's entrypoint (envsubst) into /etc/nginx/conf.d/default.conf.
COPY nginx/default.conf.template /etc/nginx/templates/default.conf.template
COPY --from=build /app/dist /usr/share/nginx/html

# Backend address as seen from inside the compose network.
ENV API_UPSTREAM=feedrank:8080

EXPOSE 8080

HEALTHCHECK --interval=30s --timeout=5s --start-period=5s --retries=3 \
    CMD wget -q -O /dev/null http://127.0.0.1:8080/healthz || exit 1
