FROM python:3.13-slim
WORKDIR /app
COPY requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt
COPY *.py config.json ./
COPY fonts fonts
COPY fixtures fixtures
RUN useradd --system organizer && mkdir data && chown organizer data && chmod -R a+rX .
USER organizer
ENV PYTHONDONTWRITEBYTECODE=1
EXPOSE 8080
CMD ["python", "server.py", "--host", "0.0.0.0"]
