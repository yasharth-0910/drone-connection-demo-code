from fastapi import FastAPI, WebSocket, WebSocketDisconnect
from fastapi.middleware.cors import CORSMiddleware
from fastapi.staticfiles import StaticFiles
from fastapi.responses import FileResponse
from pydantic import BaseModel
from datetime import datetime
from typing import List
from pathlib import Path
import json

app = FastAPI(title="Drone Gas Monitoring API", version="1.0.0")

# Serve static dashboard
STATIC_DIR = Path(__file__).parent / "static"

# CORS – allow all origins (tighten in production)
app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_credentials=True,
    allow_methods=["*"],
    allow_headers=["*"],
)


# ── Schema ───────────────────────────────────────────────
class GasReading(BaseModel):
    smoke: float
    lpg: float
    ch4: float
    c3h8: float
    h2: float
    co: float


class TimestampedReading(BaseModel):
    smoke: float
    lpg: float
    ch4: float
    c3h8: float
    h2: float
    co: float
    timestamp: str


# ── State ────────────────────────────────────────────────
latest_data: dict = {}
history: List[dict] = []          # keep last 50 readings
MAX_HISTORY = 50
connected_clients: List[WebSocket] = []


# ── REST endpoints ───────────────────────────────────────
@app.get("/")
async def root():
    return {"status": "ok", "service": "Drone Gas Monitor"}


@app.post("/drone-data")
async def receive_data(data: GasReading):
    global latest_data

    reading = data.model_dump()
    reading["timestamp"] = datetime.utcnow().isoformat()
    latest_data = reading

    # keep rolling history
    history.append(reading)
    if len(history) > MAX_HISTORY:
        history.pop(0)

    # broadcast to every connected WebSocket client
    disconnected: List[WebSocket] = []
    for client in connected_clients:
        try:
            await client.send_json(reading)
        except Exception:
            disconnected.append(client)

    for client in disconnected:
        connected_clients.remove(client)

    return {"status": "received", "timestamp": reading["timestamp"]}


@app.get("/latest")
async def get_latest():
    return latest_data if latest_data else {"status": "no data yet"}


@app.get("/history")
async def get_history():
    return history


# ── Dashboard ────────────────────────────────────────────
@app.get("/dashboard")
async def dashboard():
    return FileResponse(STATIC_DIR / "index.html")


app.mount("/static", StaticFiles(directory=STATIC_DIR), name="static")


# ── WebSocket ────────────────────────────────────────────
@app.websocket("/ws")
async def websocket_endpoint(websocket: WebSocket):
    await websocket.accept()
    connected_clients.append(websocket)

    # send latest reading immediately on connect
    if latest_data:
        await websocket.send_json(latest_data)

    try:
        while True:
            # keep connection alive; ignore incoming messages
            await websocket.receive_text()
    except WebSocketDisconnect:
        pass
    finally:
        if websocket in connected_clients:
            connected_clients.remove(websocket)
