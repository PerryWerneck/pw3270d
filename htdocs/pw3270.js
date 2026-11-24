class Session {
  constructor(canvas) {
    this.canvas = canvas;
    this.uuid = null;
    this.error = null;
    this.ready = this.create();
  }

  async create() {
    try {
      const response = await fetch("/pw3270/session", {
        method: "POST",
        headers: { Accept: "application/json" }
      });

      if (response.status !== 201) {
        const detail = (await response.text()).trim();
        throw new Error(
          detail
            ? `Failed to create session (HTTP ${response.status}): ${detail}`
            : `Failed to create session (HTTP ${response.status})`
        );
      }

      let data;
      try {
        data = await response.json();
      } catch (error) {
        throw new Error("Session create response is not JSON");
      }

      if (!data || typeof data.uuid !== "string" || !data.uuid) {
        throw new Error("Session create response missing uuid");
      }

      this.uuid = data.uuid;
      this.error = null;
      return this.uuid;
    } catch (error) {
      this.uuid = null;
      this.error = error;
      console.error("pw3270:", error);
      return null;
    }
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
