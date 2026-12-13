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
    this.cursor_row = 0;
    this.cursor_col = 0;
    this.cursor_height = 3;
    this.cursor_visible = true;
    this._cursorOn = true;
    this._cursorPainted = null;
    this._glyphs = new Map();
    this._cursorTimer = setInterval(() => this._blink_cursor(), 500);
    this._resizeObserver = new ResizeObserver(() => {
      this.set_metrics(this.rows, this.cols);
      this._post_display();
    });
    this._resizeObserver.observe(this.canvas);
    this.canvas.tabIndex = 0;
    this.canvas.addEventListener("click", () => this.canvas.focus());
    window.addEventListener("keydown", (event) => this._post_keyboard(event));
    window.addEventListener("keyup", (event) => this._post_keyboard(event));
    this.canvas.focus();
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
    this._cursorPainted = null;
    this._redraw_glyphs();
    if (this.cursor_visible && this._cursorOn) {
      this._show_cursor();
    }
  }

  _post_display() {
    if (!this.socket || this.socket.readyState !== WebSocket.OPEN) {
      return;
    }
    if (!this._metricsWidth || !this._metricsHeight) {
      return;
    }

    this.socket.send(JSON.stringify({
      event: "display",
      rows: this.rows,
      cols: this.cols
    }));
  }

  _post_keyboard(event) {
    if (!this.socket || this.socket.readyState !== WebSocket.OPEN) {
      return;
    }

    event.preventDefault();
    this.socket.send(JSON.stringify({
      event: "keyboard",
      type: event.type,
      key: event.key,
      code: event.code,
      location: event.location,
      repeat: event.repeat,
      ctrlKey: event.ctrlKey,
      shiftKey: event.shiftKey,
      altKey: event.altKey,
      metaKey: event.metaKey
    }));
  }

  _context() {
    const canvas = this.canvas;
    const ctx = canvas.getContext("2d");
    const family = getComputedStyle(canvas).fontFamily || "monospace";
    const fontSize = canvas.style.fontSize || getComputedStyle(canvas).fontSize || "16px";
    ctx.font = `${fontSize} ${family}`;
    ctx.textAlign = "left";
    ctx.textBaseline = "top";
    ctx.fillStyle = getComputedStyle(canvas).color || "#000";
    return ctx;
  }

  _glyph_key(row, col) {
    return `${row},${col}`;
  }

  _redraw_glyphs() {
    if (this.fontWidth < 1 || this.fontHeight < 1) {
      return;
    }
    for (const [key, glyph] of this._glyphs) {
      const comma = key.indexOf(",");
      const row = Number(key.slice(0, comma));
      const col = Number(key.slice(comma + 1));
      this._draw_glyph(
        row,
        col,
        glyph ? glyph.char ?? "" : "",
        glyph ? glyph.foreground : undefined,
        glyph ? glyph.background : undefined
      );
    }
  }

  _draw_glyph(row, col, text, foreground, background) {
    const x = col * this.fontWidth;
    const y = row * this.fontHeight;
    const ctx = this._context();
    text = text == null ? "" : String(text);
    const width = Math.max(text.length, 1) * this.fontWidth;
    if (background) {
      ctx.fillStyle = background;
      ctx.fillRect(x, y, width, this.fontHeight);
    } else {
      ctx.clearRect(x, y, width, this.fontHeight);
    }
    if (text) {
      ctx.fillStyle = foreground || getComputedStyle(this.canvas).color || "#000";
      ctx.fillText(text, x, y);
    }
  }

  _invert_cell(row, col) {
    const height = Math.min(this.cursor_height, this.fontHeight);
    if (this.fontWidth < 1 || this.fontHeight < 1 || height < 1) {
      return;
    }
    const ctx = this._context();
    ctx.save();
    ctx.globalCompositeOperation = "difference";
    ctx.fillStyle = "#ffffff";
    ctx.fillRect(
      col * this.fontWidth,
      row * this.fontHeight + this.fontHeight - height,
      this.fontWidth,
      height
    );
    ctx.restore();
  }

  _show_cursor() {
    if (!this.cursor_visible || !this._cursorOn || this.fontWidth < 1 || this.fontHeight < 1) {
      return;
    }

    if (
      this._cursorPainted &&
      this._cursorPainted.row === this.cursor_row &&
      this._cursorPainted.col === this.cursor_col
    ) {
      return;
    }

    this._hide_cursor();
    this._invert_cell(this.cursor_row, this.cursor_col);
    this._cursorPainted = { row: this.cursor_row, col: this.cursor_col };
  }

  _hide_cursor() {
    if (!this._cursorPainted) {
      return;
    }

    const { row, col } = this._cursorPainted;
    this._cursorPainted = null;
    this._invert_cell(row, col);
  }

  _blink_cursor() {
    this._cursorOn = !this._cursorOn;
    if (this._cursorOn && this.cursor_visible) {
      this._show_cursor();
    } else {
      this._hide_cursor();
    }
  }

  screen_update({ row, col, char, foreground, background }) {
    if (this.fontWidth < 1 || this.fontHeight < 1) {
      return;
    }

    const text = char == null ? "" : String(char);
    const length = Math.max(text.length, 1);
    for (let offset = 0; offset < length; offset++) {
      this._glyphs.set(this._glyph_key(row, col + offset), {
        char: text[offset] ?? "",
        foreground,
        background
      });
    }

    const painted = this._cursorPainted;
    this._draw_glyph(row, col, text, foreground, background);
    if (painted && painted.row === row && painted.col >= col && painted.col < col + length) {
      this._cursorPainted = null;
    }
    if (
      this.cursor_visible &&
      this._cursorOn &&
      this.cursor_row === row &&
      this.cursor_col >= col &&
      this.cursor_col < col + length
    ) {
      this._show_cursor();
    }
  }

  program_message({ message }) {
    if (this.message) {
      this.message.textContent = message ?? "";
    }
  }

  cursor_move({ row, col }) {
    this.cursor_row = Number(row);
    this.cursor_col = Number(col);
    this._show_cursor();
  }

  erase() {
    const canvas = this.canvas;
    const ctx = canvas.getContext("2d");
    ctx.save();
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.fillStyle = "black";
    ctx.fillRect(0, 0, canvas.width, canvas.height);
    ctx.restore();
    this._glyphs.clear();
    this._cursorPainted = null;
    this._show_cursor();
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
    this.socket.addEventListener("open", () => this._post_display());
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
        this.program_message(data);
        break;
      case "program_message":
        this.program_message(data);
        break;
      case "cursor_move":
        this.cursor_move(data);
        break;
      case "erase":
        this.erase();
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
