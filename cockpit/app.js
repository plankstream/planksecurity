// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// The Cockpit page: PlankSecurity's choices, in ~/.config/planksecurityrc of the user signed in to Cockpit,
// and its Home Assistant sign-in, in ~/.config/planksecurity/account.json. PlankSecurity watches both
// files, so a change here applies on the TV at once.
//
// Home Assistant is asked through Cockpit's own connection from this computer, as PlankSecurity does, so
// the token is never on a command line. The page never shows a saved token: a new one can only be typed in.

"use strict";

const $ = selector => document.querySelector(selector);

const ClientId = "https://plankstream.github.io/planksecurity/";
const Service = "io.github.plankstream.PlankSecurity";

let user = null;
let settingsFile = null;
let settings = null;    // { section: { key: value } }, as the file has them
let userEnviron = [];
let accountPath = "";
let account = {};       // address, and refreshToken or longLivedToken
let accessToken = "";   // for a sign-in with a user name, from its refresh token
let entities = null;    // Home Assistant's entities, or null when it couldn't be asked
let haProblem = "";

// Light or dark, as Cockpit's own setting says
function applyTheme() {
    const style = localStorage.getItem("shell:style") || "auto";
    const dark = style === "dark" ||
        (style === "auto" && window.matchMedia("(prefers-color-scheme: dark)").matches);
    document.documentElement.classList.toggle("dark", dark);
}
applyTheme();
window.addEventListener("storage", event => { if (event.key === "shell:style") applyTheme(); });
window.matchMedia("(prefers-color-scheme: dark)").addEventListener("change", applyTheme);

// --- The settings file ---------------------------------------------------------------------------

// Qt writes a text with a comma, quote or other special character in quotes, with \ escapes
function unquote(text) {
    if (text.length >= 2 && text.startsWith('"') && text.endsWith('"'))
        return text.slice(1, -1).replace(/\\(.)/g, "$1");
    return text;
}

function quote(text) {
    return /^\s|\s$|[,;"\\=#]/.test(text) ? `"${text.replace(/[\\"]/g, "\\$&")}"` : text;
}

// The INI file Qt writes: [Section] then Key=value lines
function parseIni(text) {
    const sections = {};
    let current = null;
    for (const raw of (text || "").split("\n")) {
        const line = raw.trim();
        if (line.length === 0 || line.startsWith(";") || line.startsWith("#")) continue;
        const header = line.match(/^\[(.+)\]$/);
        if (header) {
            current = sections[header[1]] = sections[header[1]] || {};
        } else if (current && line.includes("=")) {
            const at = line.indexOf("=");
            current[line.slice(0, at).trim()] = line.slice(at + 1).trim();
        }
    }
    return sections;
}

function writeIni(sections) {
    return Object.entries(sections)
        .filter(([, keys]) => Object.keys(keys).length > 0)
        .map(([name, keys]) => `[${name}]\n` + Object.entries(keys).map(([key, value]) => `${key}=${value}\n`).join(""))
        .join("\n");
}

// "Doorbell/Sensor" and so on, as the program names them
function value(path, fallback) {
    const [section, key] = path.split("/");
    const found = settings[section]?.[key];
    return found === undefined ? fallback : unquote(found);
}

function flag(path, fallback) {
    return value(path, fallback ? "true" : "false") === "true";
}

function number(path, fallback, lowest, highest) {
    const found = parseInt(value(path, fallback), 10);
    return Number.isNaN(found) ? fallback : Math.min(highest, Math.max(lowest, found));
}

// Saves choices, keeping everything else in the file as it is; null removes one
async function save(changes, message = "Saved. It applies on the TV at once.") {
    try {
        settings = parseIni(await settingsFile.read());
        for (const [path, newValue] of Object.entries(changes)) {
            const [section, key] = path.split("/");
            settings[section] = Object.assign({}, settings[section]);
            if (newValue === null) delete settings[section][key];
            else settings[section][key] = typeof newValue === "boolean" ? String(newValue) : quote(String(newValue));
        }
        await settingsFile.replace(writeIni(settings));
        showAlert(message, "success");
        setTimeout(() => { if ($("#alert").classList.contains("success")) $("#alert").hidden = true; }, 2500);
    } catch (ex) {
        showAlert(`Couldn't save: ${ex.message || ex}`);
    }
}

// --- Home Assistant ------------------------------------------------------------------------------

// As PlankSecurity takes a typed address: http:// and port 8123 unless given
function normalizeAddress(typed) {
    let text = typed.trim().replace(/\/+$/, "");
    if (text.length === 0) return text;
    if (!text.includes("://"))
        text = "http://" + text + (/^(\[[^\]]*\]|[^:/]+):\d+/.test(text) ? "" : ":8123");
    return text;
}

function signedIn() {
    return Boolean(account.address && (account.longLivedToken || account.refreshToken));
}

// A request to Home Assistant at the address, from this computer
async function haRequest(address, method, path, { token = "", body = "", form = null } = {}) {
    const url = new URL(address);
    const https = url.protocol === "https:";
    const http = cockpit.http({
        address: url.hostname.replace(/^\[|\]$/g, ""),
        port: parseInt(url.port || (https ? "443" : "80"), 10),
        ...(https ? { tls: {} } : {}),
    });
    const headers = {};
    if (token) headers.Authorization = `Bearer ${token}`;
    if (form) {
        headers["Content-Type"] = "application/x-www-form-urlencoded";
        body = new URLSearchParams(form).toString();
    } else if (body) {
        headers["Content-Type"] = "application/json";
    }
    try {
        const reply = await http.request({ method, path: url.pathname.replace(/\/$/, "") + path, headers, body });
        return reply ? JSON.parse(reply) : null;
    } finally {
        http.close();
    }
}

function haError(ex) {
    if (ex.status === 401) return "Home Assistant didn't accept the sign-in.";
    if (ex.status) return `Home Assistant answered ${ex.status} ${ex.reason || ""}`.trim();
    return `Couldn't reach Home Assistant: ${ex.message || ex.problem || ex}`;
}

async function token() {
    if (account.longLivedToken) return account.longLivedToken;
    if (!accessToken) {
        const tokens = await haRequest(account.address, "POST", "/auth/token", {
            form: { grant_type: "refresh_token", refresh_token: account.refreshToken, client_id: ClientId },
        });
        accessToken = tokens?.access_token || "";
    }
    return accessToken;
}

async function loadEntities() {
    entities = null;
    haProblem = "";
    if (!signedIn()) return;
    try {
        const states = await haRequest(account.address, "GET", "/api/states", { token: await token() });
        const collator = new Intl.Collator(undefined, { numeric: true });
        entities = states.map(state => ({ id: state.entity_id, name: state.attributes?.friendly_name || state.entity_id }))
            .sort((a, b) => collator.compare(a.name, b.name));
    } catch (ex) {
        haProblem = ex.status === 400 || ex.status === 401
            ? "Home Assistant signed this TV out. Sign in again." : haError(ex);
    }
}

function ofDomains(...domains) {
    return (entities || []).filter(item => domains.includes(item.id.split(".")[0]));
}

function likely(pattern) {
    return list => list.filter(item => pattern.test(item.id.replace(/_/g, " ") + " " + item.name))
        .concat(list.filter(item => !pattern.test(item.id.replace(/_/g, " ") + " " + item.name)));
}
const doorbellsFirst = likely(/doorbell|visitor|ring|bell|ding|press/i);
const tvsFirst = likely(/\btv\b|television/i);

// The account file, readable only by the user, as PlankSecurity writes it; the token goes in on stdin
async function writeAccount(newAccount) {
    const folder = accountPath.replace(/\/[^/]+$/, "");
    await cockpit.spawn(["sh", "-c", 'umask 077 && mkdir -p "$1" && cat > "$2.new" && mv -f "$2.new" "$2"', "-", folder, accountPath],
                        { err: "message" }).input(JSON.stringify(newAccount, null, 4) + "\n");
}

async function signIn(addressInput, tokenInput, button) {
    const address = normalizeAddress(addressInput.value);
    const typed = tokenInput.value.trim();
    if (!address || !typed) {
        showAlert("Type Home Assistant's address and a long-lived access token.");
        return;
    }
    button.disabled = true;
    try {
        await haRequest(address, "GET", "/api/", { token: typed });
        await writeAccount({ address, longLivedToken: typed });
        tokenInput.value = "";
        account = { address, longLivedToken: typed };
        accessToken = "";
        await loadEntities();
        render();
        showAlert(`Signed in at ${address}. PlankSecurity on the TV uses it at once.`, "success");
    } catch (ex) {
        showAlert(ex.status === 401 ? "Home Assistant didn't accept that token." : haError(ex));
    } finally {
        button.disabled = false;
    }
}

async function signOut() {
    if (!window.confirm("Sign this TV out of Home Assistant? The doorbell camera stops showing until it's signed in again."))
        return;
    try {
        if (account.refreshToken)
            await haRequest(account.address, "POST", "/auth/token", { form: { action: "revoke", token: account.refreshToken } }).catch(() => {});
        await cockpit.spawn(["rm", "-f", accountPath], { err: "message" });
        account = {};
        accessToken = "";
        entities = null;
        haProblem = "";
        render();
        showAlert("Signed out.", "success");
    } catch (ex) {
        showAlert(`Couldn't sign out: ${ex.message || ex}`);
    }
}

async function sendTestMessage() {
    const helper = `input_text.${messageHelper()}`;
    try {
        await haRequest(account.address, "POST", "/api/services/input_text/set_value", {
            token: await token(),
            body: JSON.stringify({ entity_id: helper, value: "This is how a message from Home Assistant looks." }),
        });
        showAlert("Sent through Home Assistant. It shows on the TV in a moment.", "success");
    } catch (ex) {
        showAlert(`Couldn't send it: ${haError(ex)}`);
    }
}

// --- PlankSecurity in the user's session ---------------------------------------------------------

async function running() {
    try {
        await cockpit.spawn(["busctl", "--user", "--no-pager", "status", Service], { err: "ignore", environ: userEnviron });
        return true;
    } catch {
        return false;
    }
}

async function callDoorbell(method, done) {
    try {
        await cockpit.spawn(["busctl", "--user", "call", Service, "/Doorbell", `${Service}.Doorbell`, method],
                            { err: "message", environ: userEnviron });
        showAlert(done, "success");
    } catch (ex) {
        showAlert(`Couldn't reach PlankSecurity: ${ex.message || ex}`);
    }
}

// --- Showing -------------------------------------------------------------------------------------

function element(tag, attributes = {}, ...children) {
    const node = document.createElement(tag);
    for (const [key, attribute] of Object.entries(attributes)) {
        if (key === "class") node.className = attribute;
        else if (key.startsWith("on")) node.addEventListener(key.slice(2), attribute);
        else if (attribute === true) node.setAttribute(key, "");
        else if (attribute !== false && attribute !== null && attribute !== undefined) node.setAttribute(key, attribute);
    }
    for (const child of children.flat()) {
        if (child !== null && child !== undefined && child !== false)
            node.append(child instanceof Node ? child : document.createTextNode(String(child)));
    }
    return node;
}

function rowText(title, description) {
    return element("span", { class: "row-text" },
        element("span", { class: "row-title" }, title),
        description ? element("span", { class: "muted small" }, description) : null);
}

function textRow(title, description) {
    return element("div", { class: "row" }, rowText(title, description));
}

function switchRow({ title, description = "", checked, onChange }) {
    const input = element("input", { type: "checkbox", class: "switch" });
    input.checked = checked;
    input.addEventListener("change", () => onChange(input.checked));
    return element("label", { class: "row" }, rowText(title, description), input);
}

function selectRow({ title, description = "", options, selected, onChange }) {
    if (!options.some(([optionValue]) => String(optionValue) === String(selected)))
        options = options.concat([[selected, String(selected)]]);
    const select = element("select", { class: "filter narrow" },
        options.map(([optionValue, label]) => element("option", { value: optionValue, selected: String(optionValue) === String(selected) }, label)));
    select.addEventListener("change", () => onChange(select.value));
    return element("div", { class: "row" }, rowText(title, description), select);
}

// A text saved with its button, or with Enter
function fieldRow({ title, description = "", text, placeholder = "", onSave }) {
    const input = element("input", { type: "text", class: "filter text-field", placeholder, spellcheck: "false" });
    input.value = text;
    const button = element("button", { class: "btn", onclick: () => onSave(input.value.trim()) }, "Save");
    input.addEventListener("keydown", event => { if (event.key === "Enter") onSave(input.value.trim()); });
    return element("div", { class: "row" }, rowText(title, description), element("span", { class: "field-pair" }, input, button));
}

// One Home Assistant entity: a list from Home Assistant, or the id typed when it couldn't be asked
function entityRow({ title, description, list, selected, none = null, onChange }) {
    if (entities === null)
        return fieldRow({ title, description, text: selected, placeholder: "such as " + (list.placeholder || "entity.id"), onSave: onChange });
    const options = (none ? [["", none]] : selected ? [] : [["", "Choose…"]]).concat(list.map(item => [item.id, item.name]));
    return selectRow({ title, description, options, selected, onChange });
}

function buttonRow({ title, description = "", label, disabled = false, onClick }) {
    return element("div", { class: "row" }, rowText(title, description),
        element("button", { class: "btn", disabled, onclick: onClick }, label));
}

function showAlert(text, kind = "danger") {
    $("#alert-text").textContent = text;
    $("#alert").className = `alert ${kind}`;
    $("#alert").hidden = false;
}

function nameOf(id) {
    return entities?.find(item => item.id === id)?.name || id;
}

function remotePrefix() {
    const prefix = value("Remote/ButtonPrefix", "");
    return /^[a-z0-9_]+$/.test(prefix) ? prefix : "tv_remote";
}

function messageHelper() {
    const name = value("Messages/Helper", "");
    return /^[a-z0-9_]+$/.test(name) ? name : "tv_message";
}

function renderAccount() {
    const rows = [];
    if (signedIn()) {
        rows.push(element("div", { class: "row" },
            rowText(`Signed in at ${account.address}`,
                    haProblem ? haProblem
                    : `${account.longLivedToken ? "With a long-lived access token" : "With a user name and password, from the TV"}; Home Assistant answers.`),
            element("button", { class: "btn danger-outline", onclick: signOut }, "Sign out")));
    } else {
        rows.push(textRow("Not signed in",
            "Sign in with a long-lived access token. Make one in Home Assistant under your profile › Security › Long-lived access tokens › Create token. Signing in with a user name and password is on the TV, in PlankSecurity's settings."));
    }
    const addressInput = element("input", { type: "text", class: "filter", placeholder: "192.168.1.10:8123 or https://…", spellcheck: "false" });
    addressInput.value = account.address || "";
    const tokenInput = element("input", { type: "password", class: "filter", autocomplete: "off", placeholder: signedIn() ? "A new token" : "Paste the token" });
    const button = element("button", { class: "btn primary" }, signedIn() ? "Use this token" : "Sign in");
    button.addEventListener("click", () => signIn(addressInput, tokenInput, button));
    tokenInput.addEventListener("keydown", event => { if (event.key === "Enter") signIn(addressInput, tokenInput, button); });
    rows.push(element("div", { class: "sign-in" },
        element("label", {}, "Home Assistant's address", addressInput),
        element("label", {}, "Long-lived access token", tokenInput),
        button));
    $("#account").replaceChildren(...rows);
}

function render(isRunning = render.running) {
    render.running = isRunning;
    renderAccount();

    const sensors = doorbellsFirst(ofDomains("binary_sensor", "event"));
    sensors.placeholder = "binary_sensor.front_door_visitor";
    const cameras = doorbellsFirst(ofDomains("camera"));
    cameras.placeholder = "camera.front_door";
    const background = isRunning ? "PlankSecurity is running for this user."
        : "PlankSecurity isn't running for this user now. It starts by itself at sign-in to Plasma Bigscreen.";

    $("#doorbell").replaceChildren(
        switchRow({ title: "Show the doorbell camera", description: background,
                    checked: flag("Doorbell/Enabled", true), onChange: on => save({ "Doorbell/Enabled": on }) }),
        entityRow({ title: "Doorbell", description: "What turns on when someone rings, such as a doorbell's visitor sensor",
                    list: sensors, selected: value("Doorbell/Sensor", ""), onChange: id => save({ "Doorbell/Sensor": id }) }),
        entityRow({ title: "Camera", description: "The camera to show", list: cameras,
                    selected: value("Doorbell/Camera", ""), onChange: id => save({ "Doorbell/Camera": id }) }),
        fieldRow({ title: "Faster stream address",
                   description: "Optional. Frigate's restream, rtsp:// then Frigate's address, :8554/ and the camera's name in Frigate, starts in a second or two. Empty: through Home Assistant, a few seconds slower.",
                   text: value("Doorbell/StreamAddress", ""), placeholder: "rtsp://frigate:8554/front_door",
                   onSave: text => save({ "Doorbell/StreamAddress": text }) }),
        buttonRow({ title: "Show it now", description: "Shows the camera on the TV the way a ring does",
                    label: "Show", disabled: !isRunning, onClick: () => callDoorbell("Show", "Shown on the TV.") }));

    const durations = [20, 45, 60, 120].map(s => [s, s < 60 ? `${s} seconds` : s === 60 ? "1 minute" : `${s / 60} minutes`]);
    $("#window").replaceChildren(
        selectRow({ title: "Corner", options: [[0, "Top left"], [1, "Top right"], [2, "Bottom left"], [3, "Bottom right"]],
                    selected: number("Window/Corner", 3, 0, 3), onChange: corner => save({ "Window/Corner": corner }) }),
        selectRow({ title: "Size", options: [[25, "Small"], [33, "Medium"], [45, "Large"]],
                    selected: number("Window/Size", 33, 15, 60), onChange: size => save({ "Window/Size": size }) }),
        selectRow({ title: "Stays up for", options: durations,
                    selected: number("Window/Seconds", 45, 10, 600), onChange: seconds => save({ "Window/Seconds": seconds }) }),
        switchRow({ title: "Camera sound", description: "Plays the doorbell camera's microphone over the TV's sound",
                    checked: flag("Window/Sound", false), onChange: on => save({ "Window/Sound": on }) }),
        switchRow({ title: "Also on the desktop", description: "Shows it in the Plasma desktop session too, not only in Plasma Bigscreen",
                    checked: flag("Doorbell/AlsoOnDesktop", false), onChange: on => save({ "Doorbell/AlsoOnDesktop": on }) }));

    const players = tvsFirst(ofDomains("media_player"));
    players.placeholder = "media_player.living_room_tv";
    const buttons = ofDomains("input_button").concat(ofDomains("button"));
    buttons.placeholder = "input_button.wake_tv";
    const tvEntity = value("TV/Entity", "");
    $("#tv").replaceChildren(
        entityRow({ title: "This TV", description: "The Home Assistant media player for the TV this computer is plugged into",
                    list: players, selected: tvEntity, none: "None",
                    // A new TV's network address and remote are looked up again by PlankSecurity
                    onChange: id => save({ "TV/Mac": null, "TV/Remote": null, "TV/Entity": id }) }),
        switchRow({ title: "Turn on the TV", description: "When Plasma Bigscreen starts and when this computer wakes",
                    checked: flag("TV/TurnOn", false), onChange: on => save({ "TV/TurnOn": on }) }),
        selectRow({ title: "Switch to input",
                    description: number("TV/Input", 0, 0, 4) > 0 && tvEntity && !value("TV/Remote", "") && isRunning
                        ? "Home Assistant has no remote for this TV, so the input can't be changed" : "",
                    options: [[0, "Leave it as it is"], [1, "HDMI 1"], [2, "HDMI 2"], [3, "HDMI 3"], [4, "HDMI 4"]],
                    selected: number("TV/Input", 0, 0, 4), onChange: input => save({ "TV/Input": input }) }),
        switchRow({ title: "Standby when this computer sleeps", description: "Puts the TV to standby as this computer goes to sleep",
                    checked: flag("TV/Standby", false), onChange: on => save({ "TV/Standby": on }) }),
        buttonRow({ title: "Turn on the TV now", description: "Turns it on and switches the input, the way waking this computer does",
                    label: "Turn on", disabled: !isRunning || !tvEntity,
                    onClick: () => callDoorbell("TurnOnTv", "Turning the TV on.") }),
        entityRow({ title: "Wake from Home Assistant",
                    description: "A button in Home Assistant, such as a Button helper, that turns this computer's screen on, and the TV too when chosen above",
                    list: buttons, selected: value("TV/WakeButton", ""), none: "None",
                    onChange: id => save({ "TV/WakeButton": id }) }));

    const prefix = remotePrefix();
    const missingKeys = ["up", "down", "left", "right", "ok", "back", "home", "play_pause"]
        .filter(key => entities && !entities.some(item => item.id === `input_button.${prefix}_${key}`));
    const helper = `input_text.${messageHelper()}`;
    const helperMissing = entities !== null && !entities.some(item => item.id === helper);
    $("#from-ha").replaceChildren(
        switchRow({ title: "Remote from Home Assistant",
                    description: missingKeys.length > 0 && flag("Remote/FromHomeAssistant", false)
                        ? `Home Assistant doesn't have all the buttons yet: ${missingKeys.map(key => `input_button.${prefix}_${key}`).join(", ")}. PlankSecurity's settings on the TV can make them.`
                        : `Buttons on a Home Assistant dashboard move around Plasma Bigscreen like the remote: Button helpers named input_button.${prefix}_up and so on`,
                    checked: flag("Remote/FromHomeAssistant", false), onChange: on => save({ "Remote/FromHomeAssistant": on }) }),
        fieldRow({ title: "Button names start with", description: "For more than one TV computer, give each its own; small letters, digits and _",
                   text: prefix, onSave: text => /^[a-z0-9_]+$/.test(text) ? save({ "Remote/ButtonPrefix": text }) : showAlert("Use small letters, digits and _ only.") }),
        switchRow({ title: "Messages from Home Assistant",
                    description: helperMissing && flag("Messages/FromHomeAssistant", false)
                        ? `Home Assistant doesn't have the helper ${helper} yet. Make a Text helper named "TV message" with a maximum length of 255 under Settings › Devices & services › Helpers, or with PlankSecurity's settings on the TV.`
                        : `Shows on the TV what an automation or script puts in the Text helper ${helper}`,
                    checked: flag("Messages/FromHomeAssistant", false), onChange: on => save({ "Messages/FromHomeAssistant": on }) }),
        fieldRow({ title: "Helper", description: "For more than one TV computer, give each its own; small letters, digits and _",
                   text: messageHelper(), onSave: text => /^[a-z0-9_]+$/.test(text) ? save({ "Messages/Helper": text }) : showAlert("Use small letters, digits and _ only.") }),
        buttonRow({ title: "Send a test message", description: "Sets the helper through Home Assistant, the way an automation would",
                    label: "Send", disabled: entities === null || helperMissing || !flag("Messages/FromHomeAssistant", false),
                    onClick: sendTestMessage }));
}

async function load() {
    $("#loading").hidden = false;
    $("#content").hidden = true;
    try {
        user = await cockpit.user();
        $("#user").textContent = user.name;
        const runtime = `/run/user/${user.id}`;
        userEnviron = [`XDG_RUNTIME_DIR=${runtime}`, `DBUS_SESSION_BUS_ADDRESS=unix:path=${runtime}/bus`];
        if (settingsFile) settingsFile.close();
        settingsFile = cockpit.file(`${user.home}/.config/planksecurityrc`);
        settings = parseIni(await settingsFile.read());
        accountPath = `${user.home}/.config/planksecurity/account.json`;
        const accountFile = cockpit.file(accountPath, { syntax: JSON });
        account = (await accountFile.read().catch(() => null)) || {};
        accountFile.close();
        accessToken = "";
        await loadEntities();
        render(await running());
        $("#content").hidden = false;
    } catch (ex) {
        showAlert(String(ex.message || ex.problem || ex));
    } finally {
        $("#loading").hidden = true;
    }
}

$("#reload").addEventListener("click", load);
$("#alert-close").addEventListener("click", () => { $("#alert").hidden = true; });
load();
