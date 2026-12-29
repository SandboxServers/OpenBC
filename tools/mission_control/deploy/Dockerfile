# The page for everybody (public.py). Build from tools/: docker build -f mission_control/deploy/Dockerfile .
FROM python:3.13-slim
RUN useradd --uid 10790 --no-create-home --shell /usr/sbin/nologin mission && install -d -o mission /data
WORKDIR /app
COPY mission_control/ mission_control/
USER mission
ENV PYTHONDONTWRITEBYTECODE=1 PYTHONUNBUFFERED=1
VOLUME /data
CMD ["python", "-m", "mission_control.public", "serve", "--data", "/data", "--store", "/run/store.json", "--bind", "0.0.0.0", "--port", "8795"]
