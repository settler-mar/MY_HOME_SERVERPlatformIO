const DOMAIN = "my_home_link";

const FIELDS = [
  { key: "mapping_id", label: "ID", required: true, placeholder: "boiler_enable" },
  {
    key: "ha_entity_id",
    label: "HA entity",
    required: true,
    placeholder: "switch.foo",
    type: "combo",
    pickerTag: "ha-entity-picker",
    suggest: (hass) =>
      Object.values(hass.states)
        .map((s) => ({
          value: s.entity_id,
          label: s.attributes.friendly_name
            ? `${s.entity_id} — ${s.attributes.friendly_name}`
            : s.entity_id,
        }))
        .sort((a, b) => a.value.localeCompare(b.value)),
  },
  {
    key: "ha_attribute",
    label: "HA attribute",
    type: "combo",
    dependsOn: "ha_entity_id",
    suggest: (hass, data) => {
      const st = hass.states[data.ha_entity_id];
      if (!st) return [];
      return Object.keys(st.attributes)
        .sort()
        .map((k) => ({
          value: k,
          label: `${k}: ${formatPreview(st.attributes[k])}`,
        }));
    },
  },
  { key: "esp_local_address", label: "MY_HOME address on ESP", placeholder: "lBOILER_TRANSPORT.temperature" },
  { key: "esp_state_topic", label: "Transport: HA → ESP state topic", placeholder: "my_home/.../state" },
  { key: "esp_command_topic", label: "Transport: ESP → HA command topic", placeholder: "my_home/.../cmd" },
  {
    key: "value_type",
    label: "Value type",
    type: "select",
    options: [
      { value: "string", label: "Строка" },
      { value: "number", label: "Число" },
      { value: "bool", label: "Вкл/выкл" },
      { value: "json", label: "JSON" },
    ],
    default: "string",
  },
  {
    key: "ha_service",
    label: "HA service",
    placeholder: "climate.set_hvac_mode",
    type: "combo",
    pickerTag: "ha-service-picker",
    dependsOn: "ha_entity_id",
    suggest: (hass, data) => {
      const preferredDomain = (data.ha_entity_id || "").split(".")[0];
      const out = [];
      for (const [domain, services] of Object.entries(hass.services || {})) {
        for (const svc of Object.keys(services)) {
          out.push({ value: `${domain}.${svc}`, domain });
        }
      }
      out.sort((a, b) => {
        const ap = a.domain === preferredDomain ? 0 : 1;
        const bp = b.domain === preferredDomain ? 0 : 1;
        return ap - bp || a.value.localeCompare(b.value);
      });
      return out.map((s) => ({ value: s.value, label: s.value }));
    },
  },
  {
    key: "ha_service_value_field",
    label: "Service value field",
    default: "value",
    type: "combo",
    dependsOn: "ha_service",
    suggest: (hass, data) => {
      const svc = data.ha_service || "";
      const [domain, name] = svc.split(".");
      const def = hass.services?.[domain]?.[name];
      if (!def) return [];
      return Object.keys(def.fields || {})
        .sort()
        .map((k) => ({
          value: k,
          label: def.fields[k]?.description ? `${k} — ${def.fields[k].description}` : k,
        }));
    },
  },
  {
    key: "true_value",
    label: "True value",
    default: "on",
    type: "combo",
    dependsOn: "ha_entity_id",
    suggest: (hass, data) => suggestOptionValues(hass, data),
  },
  {
    key: "false_value",
    label: "False value",
    default: "off",
    type: "combo",
    dependsOn: "ha_entity_id",
    suggest: (hass, data) => suggestOptionValues(hass, data),
  },
  { key: "retain", label: "Retain", type: "bool", default: true },
  { key: "min_interval", label: "Min interval (s)", type: "number", default: 0 },
  { key: "min_delta", label: "Min delta", type: "number", default: 0 },
];

function formatPreview(v) {
  if (v === null || v === undefined) return "—";
  const s = typeof v === "object" ? JSON.stringify(v) : String(v);
  return s.length > 40 ? s.slice(0, 37) + "…" : s;
}

function suggestOptionValues(hass, data) {
  const st = hass.states[data.ha_entity_id];
  if (!st) return [];
  const out = new Set();
  const attr = data.ha_attribute;
  if (attr && Array.isArray(st.attributes[`${attr}s`])) {
    for (const v of st.attributes[`${attr}s`]) out.add(String(v));
  }
  for (const key of ["hvac_modes", "options", "preset_modes", "fan_modes", "swing_modes"]) {
    if (Array.isArray(st.attributes[key])) {
      for (const v of st.attributes[key]) out.add(String(v));
    }
  }
  for (const v of ["on", "off"]) out.add(v);
  return [...out].sort().map((v) => ({ value: v, label: v }));
}

function formatEspParameter(mapping) {
  if (mapping.esp_local_address) return mapping.esp_local_address;
  if (
    mapping.mapping_id === "boiler_enable" ||
    (mapping.esp_state_topic || "").endsWith("/boiler/state/enabled") ||
    (mapping.esp_command_topic || "").endsWith("/boiler/cmd/enable")
  ) return "lBOILER_TRANSPORT.enable";
  if (
    mapping.mapping_id === "boiler_target_temperature" ||
    (mapping.esp_state_topic || "").endsWith("/boiler/state/target_temperature") ||
    (mapping.esp_command_topic || "").endsWith("/boiler/cmd/temperature")
  ) return "lBOILER_TRANSPORT.temperature";
  return mapping.mapping_id || "—";
}

function formatDirection(mapping) {
  if (mapping.esp_state_topic && mapping.esp_command_topic) return "HA ⇄ ESP";
  if (mapping.esp_state_topic) return "HA → ESP";
  if (mapping.esp_command_topic) return "ESP → HA";
  return "—";
}

function formatTransportDetails(mapping) {
  const rows = [];
  if (mapping.esp_state_topic) rows.push(`state: ${mapping.esp_state_topic}`);
  if (mapping.esp_command_topic) rows.push(`command: ${mapping.esp_command_topic}`);
  return rows.join(" · ");
}

const css = `
  :host { display: block; padding: 16px; color: var(--primary-text-color); }
  .bar { display: flex; align-items: center; justify-content: space-between; margin-bottom: 16px; gap: 12px; flex-wrap: wrap; }
  .bar h1 { margin: 0; font-size: 1.3rem; font-weight: 500; }
  button { background: var(--primary-color); color: var(--text-primary-color, #fff); border: 0; padding: 8px 14px; border-radius: 4px; cursor: pointer; font-size: 0.9rem; }
  button.secondary { background: var(--secondary-background-color); color: var(--primary-text-color); }
  button.danger { background: var(--error-color, #db4437); color: #fff; }
  button:disabled { opacity: 0.5; cursor: not-allowed; }
  table { width: 100%; border-collapse: collapse; background: var(--card-background-color); border-radius: 6px; overflow: hidden; }
  th, td { padding: 8px 12px; text-align: left; border-bottom: 1px solid var(--divider-color); font-size: 0.88rem; vertical-align: top; }
  th { background: var(--secondary-background-color); font-weight: 500; }
  tr:last-child td { border-bottom: none; }
  .mono { font-family: var(--code-font-family, monospace); font-size: 0.82rem; }
  .muted { color: var(--secondary-text-color); }
  .param { font-weight: 600; }
  .transport { margin-top: 2px; overflow-wrap: anywhere; }
  .actions { display: flex; gap: 6px; flex-wrap: wrap; }
  .actions button { padding: 4px 10px; font-size: 0.82rem; }
  .empty { padding: 32px; text-align: center; color: var(--secondary-text-color); background: var(--card-background-color); border-radius: 6px; }
  .modal-bg { position: fixed; inset: 0; background: rgba(0,0,0,.5); display: flex; align-items: center; justify-content: center; z-index: 100; }
  .modal { background: var(--card-background-color); color: var(--primary-text-color); padding: 20px; border-radius: 8px; max-width: 560px; width: 90%; max-height: 90vh; overflow-y: auto; overflow-anchor: none; scroll-padding: 400px; }
  .ha-inline { scroll-margin-block: 400px; }
  .modal h2 { margin: 0 0 16px; font-size: 1.1rem; }
  .field { display: flex; flex-direction: column; margin-bottom: 10px; }
  .field label { font-size: 0.8rem; color: var(--secondary-text-color); margin-bottom: 2px; }
  .field input, .field select { background: var(--secondary-background-color); color: var(--primary-text-color); border: 1px solid var(--divider-color); border-radius: 4px; padding: 6px 8px; font-size: 0.9rem; }
  .field.cb { flex-direction: row; align-items: center; gap: 8px; }
  .modal-actions { display: flex; justify-content: flex-end; gap: 8px; margin-top: 16px; }
  .pill { display: inline-block; padding: 1px 7px; border-radius: 10px; font-size: 0.72rem; background: var(--secondary-background-color); color: var(--secondary-text-color); }
  .search { background: var(--secondary-background-color); color: var(--primary-text-color); border: 1px solid var(--divider-color); border-radius: 4px; padding: 6px 10px; font-size: 0.9rem; min-width: 220px; }
  .err { color: var(--error-color, #db4437); font-size: 0.85rem; margin-top: 6px; }
  .combo { display: flex; gap: 6px; }
  .combo input { flex: 1; }
  .combo button { padding: 4px 10px; font-size: 0.85rem; min-width: 36px; }
  .picker-bg { position: fixed; inset: 0; background: rgba(0,0,0,.5); display: flex; align-items: center; justify-content: center; z-index: 200; }
  .picker { background: var(--card-background-color); color: var(--primary-text-color); padding: 14px; border-radius: 8px; width: 520px; max-width: 92%; max-height: 80vh; display: flex; flex-direction: column; }
  .picker h3 { margin: 0 0 10px; font-size: 1rem; }
  .picker input.search { width: 100%; margin-bottom: 10px; box-sizing: border-box; }
  .picker-list { overflow-y: auto; flex: 1; border: 1px solid var(--divider-color); border-radius: 4px; }
  .picker-item { padding: 7px 10px; cursor: pointer; border-bottom: 1px solid var(--divider-color); font-size: 0.88rem; }
  .picker-item:last-child { border-bottom: 0; }
  .picker-item:hover { background: var(--secondary-background-color); }
  .picker-item .mono { font-family: var(--code-font-family, monospace); color: var(--primary-text-color); }
  .picker-item .muted { font-size: 0.78rem; }
  .picker-empty { padding: 20px; text-align: center; color: var(--secondary-text-color); font-size: 0.85rem; }
  .picker-actions { display: flex; justify-content: flex-end; margin-top: 10px; }
`;

class MyHomeLinkPanel extends HTMLElement {
  constructor() {
    super();
    this.attachShadow({ mode: "open" });
    this._mappings = [];
    this._filter = "";
    this._editing = null;
    this._picker = null;
    this._error = "";
    this._timer = null;
  }

  set hass(hass) {
    const first = !this._hass;
    this._hass = hass;
    if (first) {
      this._render();
      this._refresh();
      this._timer = setInterval(() => this._refresh(), 4000);
    }
  }

  disconnectedCallback() {
    if (this._timer) clearInterval(this._timer);
  }

  async _refresh() {
    if (!this._hass) return;
    try {
      const res = await this._hass.callWS({ type: `${DOMAIN}/list` });
      this._mappings = res.mappings || [];
      this._error = "";
    } catch (e) {
      this._error = `Load failed: ${e.message || e}`;
    }
    this._render();
  }

  async _save(mapping) {
    try {
      await this._hass.callWS({ type: `${DOMAIN}/upsert`, mapping });
      this._editing = null;
      await this._refresh();
    } catch (e) {
      this._error = `Save failed: ${e.message || e}`;
      this._render();
    }
  }

  async _delete(id) {
    if (!confirm(`Удалить связку "${id}"?`)) return;
    try {
      await this._hass.callWS({ type: `${DOMAIN}/remove`, mapping_id: id });
      await this._refresh();
    } catch (e) {
      this._error = `Delete failed: ${e.message || e}`;
      this._render();
    }
  }

  async _resend(id) {
    try {
      await this._hass.callWS({ type: `${DOMAIN}/resend`, mapping_id: id });
      await this._refresh();
    } catch (e) {
      this._error = `Resend failed: ${e.message || e}`;
      this._render();
    }
  }

  async _testPublish(mapping) {
    const topic = mapping.esp_command_topic || mapping.esp_state_topic;
    if (!topic) return;
    const payload = prompt(`Publish to ${topic}:`, mapping.last_payload || "");
    if (payload === null) return;
    try {
      await this._hass.callWS({
        type: `${DOMAIN}/publish`,
        topic,
        payload,
        retain: !!mapping.retain,
      });
    } catch (e) {
      this._error = `Publish failed: ${e.message || e}`;
      this._render();
    }
  }

  _openEditor(mapping) {
    const base = {};
    for (const f of FIELDS) base[f.key] = f.default !== undefined ? f.default : "";
    this._editing = { isNew: !mapping, data: Object.assign(base, mapping || {}) };
    this._render();
  }

  _render() {
    const s = this.shadowRoot;
    const filter = (this._filter || "").toLowerCase();
    const rows = this._mappings
      .filter(
        (m) =>
          !filter ||
          (m.mapping_id || "").toLowerCase().includes(filter) ||
          (m.ha_entity_id || "").toLowerCase().includes(filter) ||
          (m.esp_local_address || "").toLowerCase().includes(filter) ||
          (m.esp_state_topic || "").toLowerCase().includes(filter) ||
          (m.esp_command_topic || "").toLowerCase().includes(filter)
      )
      .map((m) => {
        const direction = formatDirection(m);
        const transport = formatTransportDetails(m);
        const haState = m.ha_state === undefined ? "—" : m.ha_state;
        const payload = m.last_payload === null || m.last_payload === undefined ? "—" : m.last_payload;
        const ts = m.last_publish_time
          ? new Date(Date.now() - (performance.now() - m.last_publish_time * 1000)).toLocaleTimeString()
          : "";
        return `
          <tr>
            <td><strong>${escapeHtml(m.mapping_id)}</strong><div><span class="pill">${escapeHtml(direction)}</span></div></td>
            <td class="mono">${escapeHtml(m.ha_entity_id)}${m.ha_attribute ? `<div class="muted">.${escapeHtml(m.ha_attribute)}</div>` : ""}</td>
            <td class="mono">
              <div class="param">${escapeHtml(formatEspParameter(m))}</div>
              ${transport ? `<div class="muted transport">${escapeHtml(transport)}</div>` : ""}
            </td>
            <td><div class="mono">${escapeHtml(String(haState))}</div></td>
            <td><div class="mono">${escapeHtml(String(payload))}</div><div class="muted">${ts}</div></td>
            <td>
              <div class="actions">
                <button class="secondary" data-act="edit" data-id="${escapeAttr(m.mapping_id)}">Edit</button>
                <button class="secondary" data-act="resend" data-id="${escapeAttr(m.mapping_id)}">Resend</button>
                <button class="secondary" data-act="pub" data-id="${escapeAttr(m.mapping_id)}">Publish…</button>
                <button class="danger" data-act="del" data-id="${escapeAttr(m.mapping_id)}">Delete</button>
              </div>
            </td>
          </tr>`;
      })
      .join("");

    const table = this._mappings.length
      ? `<table>
          <thead><tr>
            <th>ID</th><th>HA entity</th><th>MY_HOME parameter</th><th>HA state</th><th>Last payload</th><th></th>
          </tr></thead>
          <tbody>${rows}</tbody>
         </table>`
      : `<div class="empty">Связок пока нет. Нажмите «Add mapping».</div>`;

    s.innerHTML = `
      <style>${css}</style>
      <div class="bar">
        <h1>MY HOME Link — mappings (${this._mappings.length})</h1>
        <div style="display:flex; gap:8px;">
          <input class="search" placeholder="Фильтр…" id="search" value="${escapeAttr(this._filter)}">
          <button id="add">+ Add mapping</button>
        </div>
      </div>
      ${this._error ? `<div class="err">${escapeHtml(this._error)}</div>` : ""}
      ${table}
      ${this._editing ? this._renderEditor() : ""}
      ${this._picker && this._editing ? this._renderPicker() : ""}
    `;

    s.getElementById("add").addEventListener("click", () => this._openEditor(null));
    s.getElementById("search").addEventListener("input", (e) => {
      this._filter = e.target.value;
      this._render();
      s.getElementById("search").focus();
    });
    s.querySelectorAll("button[data-act]").forEach((btn) => {
      const id = btn.getAttribute("data-id");
      const act = btn.getAttribute("data-act");
      const m = this._mappings.find((x) => x.mapping_id === id);
      btn.addEventListener("click", () => {
        if (act === "edit") this._openEditor(m);
        else if (act === "resend") this._resend(id);
        else if (act === "pub") this._testPublish(m);
        else if (act === "del") this._delete(id);
      });
    });

    if (this._editing) this._wireEditor();
    if (this._picker && this._editing) this._wirePicker();
  }

  _renderEditor() {
    const d = this._editing.data;
    const fields = FIELDS.map((f) => this._renderField(f, d)).join("");
    return `
      <div class="modal-bg" id="modal-bg">
        <div class="modal" id="modal">
          <h2>${this._editing.isNew ? "Новая связка" : "Редактировать: " + escapeHtml(d.mapping_id)}</h2>
          ${fields}
          <div class="modal-actions">
            <button class="secondary" id="cancel">Cancel</button>
            <button id="save">Save</button>
          </div>
        </div>
      </div>`;
  }

  _renderField(f, d) {
    if (f.type === "bool") {
      return `<div class="field cb">
        <input type="checkbox" id="f_${f.key}" ${d[f.key] ? "checked" : ""}>
        <label for="f_${f.key}">${f.label}</label>
      </div>`;
    }
    if (f.type === "select") {
      const opts = f.options
        .map(
          (o) =>
            `<option value="${escapeAttr(o.value)}" ${d[f.key] === o.value ? "selected" : ""}>${escapeHtml(o.label)}</option>`
        )
        .join("");
      return `<div class="field">
        <label for="f_${f.key}">${f.label}</label>
        <select id="f_${f.key}">${opts}</select>
      </div>`;
    }
    if (f.type === "combo") {
      const inlineHa = f.pickerTag && customElements.get(f.pickerTag);
      if (inlineHa) {
        return `<div class="field">
          <label>${f.label}${f.required ? " *" : ""}</label>
          <div id="haf_${f.key}" class="ha-inline"></div>
        </div>`;
      }
      return `<div class="field">
        <label for="f_${f.key}">${f.label}${f.required ? " *" : ""}</label>
        <div class="combo">
          <input type="text" id="f_${f.key}" autocomplete="off"
            value="${escapeAttr(d[f.key] ?? "")}" placeholder="${escapeAttr(f.placeholder || "")}"
            ${f.required ? "required" : ""}>
          <button type="button" class="secondary" data-pick="${escapeAttr(f.key)}" title="Выбрать из списка">…</button>
        </div>
      </div>`;
    }
    const type = f.type === "number" ? "number" : "text";
    const step = f.key === "min_delta" ? "0.01" : "1";
    return `<div class="field">
      <label for="f_${f.key}">${f.label}${f.required ? " *" : ""}</label>
      <input type="${type}" ${type === "number" ? `step="${step}"` : ""} id="f_${f.key}"
        value="${escapeAttr(d[f.key] ?? "")}" placeholder="${escapeAttr(f.placeholder || "")}"
        ${f.required ? "required" : ""} ${this._editing.isNew ? "" : f.key === "mapping_id" ? "readonly" : ""}>
    </div>`;
  }

  _suggestItems(f, d) {
    if (!f.suggest || !this._hass) return [];
    try {
      return f.suggest(this._hass, d) || [];
    } catch (e) {
      return [];
    }
  }

  _openPicker(fieldKey) {
    const current = this._collectEditorValues();
    this._editing.data = { ...this._editing.data, ...current };
    this._picker = { fieldKey, filter: "" };
    this._render();
    const s = this.shadowRoot;
    const search = s.getElementById("picker-search");
    if (search) search.focus();
  }

  _closePicker() {
    this._picker = null;
    this._render();
  }

  _pickValue(value) {
    const s = this.shadowRoot;
    const el = s.getElementById(`f_${this._picker.fieldKey}`);
    if (el) {
      el.value = value;
      el.dispatchEvent(new Event("input", { bubbles: true }));
      el.dispatchEvent(new Event("change", { bubbles: true }));
    }
    this._refreshDependentLists(this._picker.fieldKey);
    this._closePicker();
  }

  _renderPicker() {
    if (!this._picker) return "";
    const f = FIELDS.find((x) => x.key === this._picker.fieldKey);
    if (!f) return "";
    const useHa = f.pickerTag && customElements.get(f.pickerTag);
    const body = useHa
      ? `<div id="ha-picker-slot"></div>`
      : this._renderCustomPickerBody(f);
    const search = useHa
      ? ""
      : `<input id="picker-search" class="search" placeholder="Поиск…" value="${escapeAttr(this._picker.filter)}">`;
    return `
      <div class="picker-bg" id="picker-bg">
        <div class="picker">
          <h3>${escapeHtml(f.label)} — выбрать</h3>
          ${search}
          ${body}
          <div class="picker-actions">
            <button class="secondary" id="picker-cancel">Закрыть</button>
          </div>
        </div>
      </div>`;
  }

  _renderCustomPickerBody(f) {
    const items = this._suggestItems(f, this._editing.data);
    const flt = (this._picker.filter || "").toLowerCase();
    const filtered = flt
      ? items.filter(
          (o) =>
            (o.value || "").toLowerCase().includes(flt) ||
            (o.label || "").toLowerCase().includes(flt)
        )
      : items;
    const list = filtered.length
      ? filtered
          .slice(0, 500)
          .map(
            (o) => `<div class="picker-item" data-val="${escapeAttr(o.value)}">
              <div class="mono">${escapeHtml(o.value)}</div>
              ${o.label && o.label !== o.value ? `<div class="muted">${escapeHtml(o.label)}</div>` : ""}
            </div>`
          )
          .join("")
      : `<div class="picker-empty">Ничего не найдено</div>`;
    return `<div class="picker-list" id="picker-list">${list}</div>`;
  }

  _wirePicker() {
    const s = this.shadowRoot;
    const bg = s.getElementById("picker-bg");
    if (!bg) return;
    bg.addEventListener("click", (e) => {
      if (e.target.id === "picker-bg") this._closePicker();
    });
    s.getElementById("picker-cancel").addEventListener("click", () => this._closePicker());

    const f = FIELDS.find((x) => x.key === this._picker.fieldKey);
    const slot = s.getElementById("ha-picker-slot");
    if (f && f.pickerTag && customElements.get(f.pickerTag) && slot) {
      const el = document.createElement(f.pickerTag);
      el.hass = this._hass;
      el.value = this._editing.data[f.key] || "";
      el.style.display = "block";
      el.style.width = "100%";
      el.addEventListener("value-changed", (e) => {
        const v = e.detail?.value;
        if (v !== undefined && v !== null && v !== "") this._pickValue(String(v));
      });
      slot.appendChild(el);
      setTimeout(() => {
        const inner = el.shadowRoot && el.shadowRoot.querySelector("input");
        if (inner) inner.focus();
      }, 50);
      return;
    }

    const search = s.getElementById("picker-search");
    if (!search) return;
    search.addEventListener("input", (e) => {
      this._picker.filter = e.target.value;
      const list = s.getElementById("picker-list");
      const f = FIELDS.find((x) => x.key === this._picker.fieldKey);
      const items = this._suggestItems(f, this._editing.data);
      const flt = (this._picker.filter || "").toLowerCase();
      const filtered = flt
        ? items.filter(
            (o) =>
              (o.value || "").toLowerCase().includes(flt) ||
              (o.label || "").toLowerCase().includes(flt)
          )
        : items;
      list.innerHTML = filtered.length
        ? filtered
            .slice(0, 500)
            .map(
              (o) => `<div class="picker-item" data-val="${escapeAttr(o.value)}">
                <div class="mono">${escapeHtml(o.value)}</div>
                ${o.label && o.label !== o.value ? `<div class="muted">${escapeHtml(o.label)}</div>` : ""}
              </div>`
            )
            .join("")
        : `<div class="picker-empty">Ничего не найдено</div>`;
      this._wirePickerItems();
    });
    s.getElementById("picker-search").focus();
    this._wirePickerItems();
  }

  _wirePickerItems() {
    const s = this.shadowRoot;
    s.querySelectorAll(".picker-item").forEach((it) => {
      it.addEventListener("click", () => this._pickValue(it.getAttribute("data-val")));
    });
  }

  _collectEditorValues() {
    const s = this.shadowRoot;
    const out = {};
    for (const f of FIELDS) {
      if (f.type === "combo" && f.pickerTag && customElements.get(f.pickerTag)) {
        out[f.key] = this._editing.data[f.key] || "";
        continue;
      }
      const el = s.getElementById(`f_${f.key}`);
      if (!el) continue;
      if (f.type === "bool") out[f.key] = el.checked;
      else if (f.type === "number") out[f.key] = el.value === "" ? 0 : Number(el.value);
      else out[f.key] = el.value;
    }
    return out;
  }

  _refreshDependentLists(_changedKey) {
    if (!this._editing) return;
    const current = this._collectEditorValues();
    this._editing.data = { ...this._editing.data, ...current };
  }

  _wireEditor() {
    const s = this.shadowRoot;
    s.getElementById("cancel").addEventListener("click", () => {
      this._editing = null;
      this._render();
    });
    s.getElementById("modal-bg").addEventListener("click", (e) => {
      if (e.target.id === "modal-bg") {
        this._editing = null;
        this._render();
      }
    });
    for (const f of FIELDS) {
      const el = s.getElementById(`f_${f.key}`);
      if (!el) continue;
      el.addEventListener("input", () => this._refreshDependentLists(f.key));
      el.addEventListener("change", () => this._refreshDependentLists(f.key));
    }
    s.querySelectorAll("button[data-pick]").forEach((btn) => {
      btn.addEventListener("click", () => this._openPicker(btn.getAttribute("data-pick")));
    });
    for (const f of FIELDS) {
      if (f.type !== "combo" || !f.pickerTag || !customElements.get(f.pickerTag)) continue;
      const slot = s.getElementById(`haf_${f.key}`);
      if (!slot) continue;
      slot.innerHTML = "";
      const el = document.createElement(f.pickerTag);
      el.hass = this._hass;
      el.value = this._editing.data[f.key] || "";
      el.style.display = "block";
      el.addEventListener("value-changed", (e) => {
        const v = e.detail?.value ?? "";
        this._editing.data[f.key] = String(v);
        this._refreshDependentLists(f.key);
      });
      slot.appendChild(el);
    }
    s.getElementById("save").addEventListener("click", () => {
      const out = this._collectEditorValues();
      if (!out.mapping_id || !out.ha_entity_id) {
        this._error = "ID и HA entity обязательны";
        this._render();
        return;
      }
      this._save(out);
    });
  }
}

function escapeHtml(s) {
  return String(s).replace(/[&<>"']/g, (c) => (
    { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]
  ));
}
function escapeAttr(s) {
  return escapeHtml(s);
}

customElements.define("my-home-link-panel", MyHomeLinkPanel);
