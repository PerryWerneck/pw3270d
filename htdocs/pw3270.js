class Session {
  constructor(canvas) {
    this.canvas = canvas;
    this.message = document.getElementById("message");
    this.active_state = document.getElementById("active_state");
    this.control_unit_state = document.getElementById("control_unit_state");
    this.session_ownership_state = document.getElementById("session_ownership_state");
    this.script_state = document.getElementById("script_state");
    this.luname = document.getElementById("luname");
    this.cursor_position = document.getElementById("cursor_position");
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
    this.cursor_visible = false;
    this._cursorOn = true;
    this._cursorPainted = null;
    this._glyphs = new Map();
    this._cursorTimer = setInterval(() => this._blink_cursor(), 500);
    this.redraw = false;
    this._resizeObserver = new ResizeObserver(() => {
      this.redraw = true;
    });
    this._resizeObserver.observe(this.canvas);
    this._redrawTimer = setInterval(() => {
      if (this.redraw) {
        this.set_metrics(this.rows, this.cols);
        this._post_display();
        this.redraw = false;
      }
    }, 1000);
    this._composing = false;
    this._composed = "";
    this.canvas.tabIndex = 0;
    this._ime = this._create_ime();
    this.canvas.addEventListener("click", () => this._ime.focus());
    this.canvas.parentElement.addEventListener("click", () => this._ime.focus());
    window.addEventListener("keydown", (event) => this._post_keyboard(event));
    window.addEventListener("keyup", (event) => this._post_keyboard(event));
    window.addEventListener("keypress", (event) => this._post_keyboard(event));
    this._bind_actions();
    this._ime.focus();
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

  _post_action(name, arg) {
    if (!this.socket || this.socket.readyState !== WebSocket.OPEN) {
      return;
    }
    this.socket.send(JSON.stringify({
      event: "action",
      name: name,
      arg: arg
    }));
  }

  _bind_actions() {
    const root = document.getElementById("workspace") || document.getElementById("keypad");
    if (!root) {
      return;
    }
    root.addEventListener("mousedown", (event) => {
      if (event.target.closest("button")) {
        event.preventDefault();
      }
    });
    root.addEventListener("click", (event) => {
      const button = event.target.closest("button[data-action]");
      if (!button) {
        return;
      }
      const name = button.dataset.action;
      const numeric = Number(button.dataset.arg);
      const arg = Number.isFinite(numeric) ? numeric : button.dataset.arg;
      this._post_action(name, arg);
      if (this._ime) {
        this._ime.focus();
      }
    });
  }

  _create_ime() {
    const ime = document.createElement("textarea");
    ime.className = "pw3270-ime";
    ime.tabIndex = 0;
    ime.spellcheck = false;
    ime.setAttribute("autocomplete", "off");
    ime.setAttribute("autocorrect", "off");
    ime.setAttribute("autocapitalize", "off");
    ime.setAttribute("wrap", "off");
    ime.setAttribute("aria-hidden", "true");
    ime.addEventListener("compositionstart", () => {
      this._composing = true;
    });
    ime.addEventListener("compositionend", (event) => this._post_composition(event));
    ime.addEventListener("input", (event) => this._post_ime_input(event));
    this.canvas.parentElement.appendChild(ime);
    return ime;
  }

  _is_text_key(event) {
    if (!event.key || event.key.length !== 1) {
      return false;
    }
    if (event.metaKey) {
      return false;
    }
    if (event.ctrlKey && !event.altKey) {
      return false;
    }
    if (event.altKey && !event.ctrlKey) {
      return false;
    }
    return true;
  }

  _character_from_event(event) {
    if (event.key && event.key.length === 1) {
      return event.key;
    }
    if (event.charCode) {
      return String.fromCharCode(event.charCode);
    }
    return "";
  }

  _send_keyboard(type, key, event) {
    this.socket.send(JSON.stringify({
      event: type,
      key: key,
      code: event && event.code || "",
      location: event && event.location || 0,
      repeat: !!(event && event.repeat),
      ctrlKey: !!(event && event.ctrlKey),
      shiftKey: !!(event && event.shiftKey),
      altKey: !!(event && event.altKey),
      metaKey: !!(event && event.metaKey)
    }));
  }

  _post_keypress_text(text, event) {
    if (!text || !this.socket || this.socket.readyState !== WebSocket.OPEN) {
      return;
    }
    if (this._composed === text) {
      return;
    }
    this._composed = text;
    this._send_keyboard("keypress", text, event || {});
    queueMicrotask(() => {
      if (this._composed === text) {
        this._composed = "";
      }
    });
  }

  _flush_ime() {
    if (!this._ime) {
      return;
    }
    const text = this._ime.value;
    this._ime.value = "";
    this._post_keypress_text(text, {});
  }

  _post_ime_input(event) {
    if (this._composing || event.isComposing) {
      return;
    }
    this._flush_ime();
  }

  _post_composition(event) {
    this._composing = false;
    const text = event.data || (this._ime ? this._ime.value : "");
    if (this._ime) {
      this._ime.value = "";
    }
    this._post_keypress_text(text, event);
  }

  _post_keyboard(event) {
    if (!this.socket || this.socket.readyState !== WebSocket.OPEN) {
      return;
    }

    if (event.isComposing || event.key === "Dead" || event.key === "Process" || this._composing) {
      return;
    }

    if (event.type === "keypress") {
      if (this._ime && document.activeElement === this._ime) {
        return;
      }
      const key = this._character_from_event(event);
      if (!key) {
        return;
      }
      event.preventDefault();
      this._post_keypress_text(key, event);
      return;
    }

    if (this._is_text_key(event)) {
      return;
    }

    event.preventDefault();
    this._send_keyboard(event.type, event.key, event);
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

  set_active_state({ symbol }) {
    if (this.active_state) {
      this.active_state.textContent = symbol ?? "";
    }
  }

  set_control_unit_state({ symbol }) {
    if (!this.control_unit_state) {
      return;
    }
    const text = symbol ?? "";
    this.control_unit_state.textContent = text;
    this.control_unit_state.style.textDecoration = text ? "underline" : "none";
  }

  set_session_ownership_state({ symbol }) {
    if (this.session_ownership_state) {
      this.session_ownership_state.textContent = symbol ?? "";
    }
  }

  set_script_state({ symbol, name }) {
    if (!this.script_state) {
      return;
    }
    this.script_state.textContent = symbol ?? "";
    this.script_state.title = name ?? "";
  }

  set_luname({ name }) {
    if (this.luname) {
      this.luname.textContent = name ?? "";
    }
  }

  cursor_move({ row, col }) {
    this._hide_cursor();
    this.cursor_row = Number(row);
    this.cursor_col = Number(col);
    this.cursor_visible = true;
    this._cursorOn = true;
    this._show_cursor();
    if (this.cursor_position) {
      this.cursor_position.textContent = `${this.cursor_row + 1}/${this.cursor_col + 1}`;
    }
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
      // console.log("pw3270: websocket message", event.data);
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
      case "active_state":
        this.set_active_state(data);
        break;
      case "control_unit_state":
        this.set_control_unit_state(data);
        break;
      case "session_ownership_state":
        this.set_session_ownership_state(data);
        break;
      case "script_state":
        this.set_script_state(data);
        break;
      case "luname":
        this.set_luname(data);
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
