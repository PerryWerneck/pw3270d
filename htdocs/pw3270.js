class Session {
  constructor(canvas) {
    this.canvas = canvas;
    this.message = document.getElementById("message");
    this.uuid = null;
    this.error = null;
    this.socket = null;
    this.rows = 24;
    this.cols = 80;
    this.fontWidth = 0;
    this.fontHeight = 0;
    this._resizeObserver = new ResizeObserver(() => {
      this.set_metrics(this.rows, this.cols);
    });
    this._resizeObserver.observe(this.canvas);
    if (document.fonts && document.fonts.ready) {
      document.fonts.ready.then(() => this.set_metrics(this.rows, this.cols));
    }
    this.ready = this.create();
  }

  set_metrics(rows, cols) {
    this.rows = rows;
    this.cols = cols;

    const canvas = this.canvas;
    const cssWidth = canvas.clientWidth;
    if (cssWidth < 1 || rows < 1 || cols < 1) {
      return;
    }

    const ctx = canvas.getContext("2d");
    const family = getComputedStyle(canvas).fontFamily || "monospace";
    const probe = 100;
    ctx.font = `${probe}px ${family}`;
    const probeWidth = ctx.measureText("M".repeat(cols)).width;
    if (probeWidth < 1) {
      return;
    }

    const fontSize = (cssWidth * probe) / probeWidth;
    ctx.font = `${fontSize}px ${family}`;
    const fontMetrics = ctx.measureText("M");
    const ascent = fontMetrics.fontBoundingBoxAscent;
    const descent = fontMetrics.fontBoundingBoxDescent;
    const lineHeight =
      Number.isFinite(ascent) && Number.isFinite(descent)
        ? ascent + descent
        : fontSize * 1.2;
    this.fontWidth = fontMetrics.width;
    this.fontHeight = lineHeight;
    const cssHeight = Math.ceil(lineHeight * rows);
    const fontKey = Math.round(fontSize * 1000);

    if (
      this._metricsWidth === cssWidth &&
      this._metricsHeight === cssHeight &&
      this._metricsFont === fontKey
    ) {
      return;
    }

    this._metricsWidth = cssWidth;
    this._metricsHeight = cssHeight;
    this._metricsFont = fontKey;

    const dpr = window.devicePixelRatio || 1;
    canvas.style.height = `${cssHeight}px`;
    canvas.style.fontSize = `${fontSize}px`;
    canvas.width = Math.max(1, Math.round(cssWidth * dpr));
    canvas.height = Math.max(1, Math.round(cssHeight * dpr));
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.font = `${fontSize}px ${family}`;
  }

  screen_update({ row, col, char }) {
    if (this.fontWidth < 1 || this.fontHeight < 1) {
      return;
    }

    const x = col * this.fontWidth;
    const y = row * this.fontHeight;
    const text = char == null ? "" : String(char);
    const canvas = this.canvas;
    const ctx = canvas.getContext("2d");
    const family = getComputedStyle(canvas).fontFamily || "monospace";
    const fontSize = canvas.style.fontSize || getComputedStyle(canvas).fontSize || "16px";
    ctx.font = `${fontSize} ${family}`;
    ctx.textAlign = "left";
    ctx.textBaseline = "top";
    ctx.clearRect(x, y, Math.max(text.length, 1) * this.fontWidth, this.fontHeight);
    if (text) {
      ctx.fillText(text, x, y);
    }
  }

  async create() {
    try {
      const response = await fetch("/pw3270/session", {
        method: "POST",
        headers: { Accept: "application/json" }
      });

      const body = await response.text();
      let payload;
      try {
        payload = JSON.parse(body);
      } catch (error) {
        throw new Error(
          body.trim()
            ? `Failed to create session (HTTP ${response.status}): ${body.trim()}`
            : `Failed to create session (HTTP ${response.status})`
        );
      }

      if (!payload || payload.status !== "success") {
        const detail = Session.jsendDetail(payload);
        throw new Error(
          detail
            ? `Failed to create session (HTTP ${response.status}): ${detail}`
            : `Failed to create session (HTTP ${response.status})`
        );
      }

      const uuid = payload.data && payload.data.uuid;
      if (typeof uuid !== "string" || !uuid) {
        throw new Error("Session create response missing uuid");
      }

      this.uuid = uuid;
      this.error = null;
      this.connect();
      return this.uuid;
    } catch (error) {
      this.uuid = null;
      this.error = error;
      console.error("pw3270:", error);
      return null;
    }
  }

  connect() {
    if (!this.uuid) {
      return;
    }

    if (this.socket) {
      this.socket.close();
      this.socket = null;
    }

    const protocol = location.protocol === "https:" ? "wss:" : "ws:";
    this.socket = new WebSocket(`${protocol}//${location.host}/pw3270/ws/${this.uuid}`);
    this.socket.addEventListener("error", (event) => {
      console.error("pw3270: websocket error", event);
    });
    this.socket.addEventListener("message", (event) => this.onMessage(event));
  }

  onMessage(event) {
    let payload;
    try {
      console.log("pw3270: websocket message", event.data);
      payload = JSON.parse(event.data);
    } catch (error) {
      console.error("pw3270:", error);
      return;
    }

    if (!payload || payload.status !== "success") {
      const detail = Session.jsendDetail(payload);
      this.error = new Error(detail || "websocket message failed");
      console.error("pw3270:", this.error);
      return;
    }

    const data = payload.data;
    if (!data || typeof data !== "object") {
      return;
    }

    if(!data.event) {
      return;
    }

    switch (data.event) {
      case "ready":
        this.set_metrics(Number(data.rows), Number(data.cols));
        if (this.message) {
          this.message.textContent = data.message ?? "";
        }
        break;
      case "screen_update":
        this.screen_update(data);
        break;
      default:
        console.warn("pw3270: unknown event", data.event);
    }

  }

  static jsendDetail(payload) {
    if (!payload || typeof payload !== "object") {
      return "";
    }
    if (typeof payload.message === "string" && payload.message) {
      return payload.message;
    }
    const data = payload.data;
    if (!data || typeof data !== "object") {
      return "";
    }
    if (typeof data.message === "string" && data.message) {
      return data.message;
    }
    if (typeof data.detail === "string" && data.detail) {
      return data.detail;
    }
    if (typeof data.title === "string" && data.title) {
      return data.title;
    }
    return "";
  }

  static autoload() {
    const canvas = document.getElementById("pw3270");
    return canvas ? new Session(canvas) : null;
  }
}

if (document.readyState === "loading") {
  document.addEventListener("DOMContentLoaded", Session.autoload);
} else {
  Session.autoload();
}
