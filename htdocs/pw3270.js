class Session {
  constructor(canvas) {
    this.canvas = canvas;
    this.uuid = null;
    this.error = null;
    this.socket = null;
    this.ready = this.create();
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
