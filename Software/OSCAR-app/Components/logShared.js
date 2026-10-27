/**
 * logShared.js - Small helpers shared by the Error Logging page scripts
 * (integrationTests.js, flightLogs.js, firmwareTests.js).
 *
 * Load after log.js and before the scripts that use these helpers.
 */

/**
 * Opens one of the page's <dialog class="configuration-review-dialog"> popups
 * (the same popup style as Load & Save) and resolves true if the user confirmed,
 * false if they cancelled, pressed Escape, or closed it.
 *
 * Inside the dialog:
 *   data-dialog-confirm  on the button(s) that mean "go ahead"
 *   data-dialog-cancel   on the button(s) that mean "cancel" (X button, Cancel button)
 */
function openLogDialog(dialog) {
  if (!dialog) {
    return Promise.reject(new Error("The confirmation popup is missing from the page."));
  }

  return new Promise((resolve) => {
    const confirmButtons = dialog.querySelectorAll("[data-dialog-confirm]");
    const cancelButtons  = dialog.querySelectorAll("[data-dialog-cancel]");

    const handleConfirm = () => dialog.close("confirm");
    const handleCancel  = () => dialog.close("cancel");
    const handleClose   = () => {
      confirmButtons.forEach((b) => b.removeEventListener("click", handleConfirm));
      cancelButtons.forEach((b) => b.removeEventListener("click", handleCancel));
      resolve(dialog.returnValue === "confirm");
    };

    confirmButtons.forEach((b) => b.addEventListener("click", handleConfirm));
    cancelButtons.forEach((b) => b.addEventListener("click", handleCancel));
    dialog.addEventListener("close", handleClose, { once: true });

    /* returnValue survives between openings. Without this reset, pressing Escape
     * the second time would still read as "confirm" from the first time. */
    dialog.returnValue = "";
    dialog.showModal();
  });
}

/** Shows an error in the page's error modal (errorHandler.js), or the console as a fallback */
function reportLogError(message) {
  if (typeof showError === "function") showError(message);
  else console.error(message);
}

/**
 * Finds a key (case-insensitive, stray spaces ignored) at any depth and returns
 * its value of any type, or undefined if it is not there.
 */
function findKeyDeep(obj, keys, depth = 0) {
  if (!obj || typeof obj !== "object" || depth > 5) return undefined;
  const wanted = keys.map((k) => k.toLowerCase());

  for (const [k, v] of Object.entries(obj)) {
    if (wanted.includes(k.trim().toLowerCase())) return v;
  }
  for (const v of Object.values(obj)) {
    const found = findKeyDeep(v, keys, depth + 1);
    if (found !== undefined) return found;
  }
  return undefined;
}

/**
 * Calls the backend and returns the parsed response. Throws a readable Error if
 * the backend is missing, nothing came back, the text is not JSON, or the
 * firmware/C module answered with an ERROR key.
 *
 *   api: "populateAll"  -> backendAPI.populateAll(command)
 *        "updateValue"  -> backendAPI.updateValue(command, payload)
 */
async function callFirmware(api, command, payload = "") {
  const backend = window.backendAPI;
  if (!backend || typeof backend[api] !== "function") {
    throw new Error("Backend API not available.");
  }

  const raw = api === "populateAll"
    ? await backend.populateAll(command)
    : await backend.updateValue(command, payload);

  if (raw === null || raw === undefined || raw === "") {
    throw new Error(`${command} returned no response.`);
  }

  let response = raw;
  if (typeof raw === "string") {
    try {
      response = JSON.parse(raw);
    } catch {
      throw new Error(`${command} returned an unreadable response.`);
    }
  }

  if (response && typeof response === "object") {
    const errorKey = Object.keys(response).find((k) => k.trim().toUpperCase() === "ERROR");
    if (errorKey) throw new Error(`${command} failed: ${response[errorKey]}`);
  }
  return response;
}