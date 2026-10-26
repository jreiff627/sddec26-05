/**
 * inputLimits.js - Enforces maximum input sizes on the UI.
 *
 * Tag an input with data-type and this script keeps it inside that size:
 *
 *   data-type="string"  data-max-bytes="16"   text inputs (UTF-8 byte length)
 *   data-type="int8"                          -128 .. 127
 *   data-type="uint8"                         0 .. 255
 *   data-type="int16"                         -32768 .. 32767
 *   data-type="uint16"                        0 .. 65535
 *
 * Optional:
 *   data-scale="100"   for decimals sent as fixed-point integers (3.7 V -> 370).
 *                      The scaled value must fit the type. Leave it off until the
 *                      firmware team decides how decimals are represented.
 *   data-label="..."   name used in error messages (defaults to the <label for>).
 *
 * The input's own min / max attributes still apply. The effective range is the
 * overlap of min / max and the type's range, so the page can be narrower than
 * the type but never wider.
 *
 * Why this exists: min / max / maxlength in HTML do not stop a user typing or
 * pasting a bad value into a number input, and maxlength counts characters,
 * not bytes. This script checks the real value on "change", before the page's
 * own listener (which would send it to the drone) ever sees it.
 *
 * Load this BEFORE the page's own script, after nothing else:
 *   <script src="../Components/inputLimits.js"></script>
 * It uses showError() from errorHandler.js when that is available.
 */
(function () {
  const TYPE_RANGES = {
    int8:   [-128, 127],
    uint8:  [0, 255],
    int16:  [-32768, 32767],
    uint16: [0, 65535],
  };

  const isLimited = (el) => el instanceof HTMLInputElement && !!el.dataset.type;

  function report(message) {
    if (typeof showError === "function") showError(message);
    else console.error(message);
  }

  function labelFor(el) {
    if (el.dataset.label) return el.dataset.label;
    const label = el.id ? document.querySelector(`label[for="${CSS.escape(el.id)}"]`) : null;
    return (label?.textContent || el.dataset.setting || el.id || "Value").trim();
  }

  const byteLength = (text) => new TextEncoder().encode(text).length;

  /* Overlap of the type's range (after scaling) and the input's own min / max */
  function effectiveRange(el) {
    const [typeMin, typeMax] = TYPE_RANGES[el.dataset.type];
    const scale = parseFloat(el.dataset.scale) || 1;
    let min = typeMin / scale;
    let max = typeMax / scale;

    const attrMin = parseFloat(el.min);
    const attrMax = parseFloat(el.max);
    if (!Number.isNaN(attrMin)) min = Math.max(min, attrMin);
    if (!Number.isNaN(attrMax)) max = Math.min(max, attrMax);
    return [min, max];
  }

  /* Returns an error message, or null if the value is fine */
  function validate(el) {
    const type = el.dataset.type;
    const name = labelFor(el);

    if (type === "string") {
      const maxBytes = parseInt(el.dataset.maxBytes, 10);
      if (Number.isNaN(maxBytes)) return null;
      const bytes = byteLength(el.value);
      return bytes > maxBytes
        ? `${name} can be at most ${maxBytes} bytes (it is ${bytes}). Some characters, such as accented letters, use more than one byte.`
        : null;
    }

    if (!TYPE_RANGES[type]) return null;

    const raw = el.value.trim();
    const value = Number(raw);
    if (raw === "" || !Number.isFinite(value)) return `${name} must be a number.`;

    /* A whole step (or none) means whole numbers only, unless a scale is set */
    const step = parseFloat(el.step);
    const wholeOnly = !el.dataset.scale && (Number.isNaN(step) || Number.isInteger(step));
    if (wholeOnly && !Number.isInteger(value)) return `${name} must be a whole number.`;

    const [min, max] = effectiveRange(el);
    if (value < min || value > max) return `${name} must be between ${min} and ${max}.`;
    return null;
  }

  /* Pull the HTML attributes in line with the declared size */
  function applyAttributes() {
    document.querySelectorAll("input[data-type]").forEach((el) => {
      if (el.dataset.type === "string") {
        /* Every character is at least 1 byte, so this never blocks a valid value */
        const maxBytes = parseInt(el.dataset.maxBytes, 10);
        if (!Number.isNaN(maxBytes)) el.maxLength = maxBytes;
      } else if (TYPE_RANGES[el.dataset.type]) {
        const [min, max] = effectiveRange(el);
        el.min = String(min);
        el.max = String(max);
      }
    });
  }

  /* Live hint shown when a keystroke or paste is blocked by the limit */
  const hintTimers = new WeakMap();

  function showHint(el, message) {
    let hint = el.nextElementSibling;
    if (!hint || !hint.classList.contains("input-limit-hint")) {
      hint = document.createElement("div");
      hint.className = "input-limit-hint";
      hint.setAttribute("role", "status");
      el.insertAdjacentElement("afterend", hint);
    }
    hint.textContent = message;
    hint.classList.add("visible");
    el.classList.add("input-limit-reached");

    clearTimeout(hintTimers.get(el));
    hintTimers.set(el, setTimeout(() => hideHint(el), 3000));
  }

  function hideHint(el) {
    const hint = el.nextElementSibling;
    if (hint && hint.classList.contains("input-limit-hint")) hint.classList.remove("visible");
    el.classList.remove("input-limit-reached");
  }

  document.addEventListener("beforeinput", (e) => {
    const el = e.target;
    if (!isLimited(el) || el.dataset.type !== "string") return;
    if (!e.inputType.startsWith("insert")) return;       /* deletes are always fine */

    const maxBytes = parseInt(el.dataset.maxBytes, 10);
    if (Number.isNaN(maxBytes)) return;

    const inserted = e.data ?? "";
    const start = el.selectionStart ?? el.value.length;
    const end = el.selectionEnd ?? el.value.length;
    const projected = el.value.slice(0, start) + inserted + el.value.slice(end);

    if (byteLength(projected) > maxBytes) {
      e.preventDefault();
      showHint(el, `${labelFor(el)} is limited to ${maxBytes} bytes. Extra characters can't be added.`);
    }
  });

  document.addEventListener("focusout", (e) => {
    if (isLimited(e.target)) hideHint(e.target);
  });

  /* Remember the value from before the edit so a rejected edit can be undone.
   * (Pages fill inputs from the drone with el.value = ..., which fires no event.) */
  document.addEventListener("focusin", (e) => {
    if (isLimited(e.target)) e.target.dataset.prevValue = e.target.value;
  });

  /* Capture phase on document runs before the page's own change listeners */
  document.addEventListener("change", (e) => {
    const el = e.target;
    if (!isLimited(el)) return;

    const problem = validate(el);
    if (!problem) {
      el.dataset.prevValue = el.value;
      return;
    }

    e.stopPropagation();                         /* page never sends the bad value */
    el.value = el.dataset.prevValue ?? el.defaultValue;
    report(problem);
  }, true);

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", applyAttributes);
  } else {
    applyAttributes();
  }

  /* For code that sets values itself (Load & Save, populate) and needs the same check */
  window.inputLimits = { validate };
})();