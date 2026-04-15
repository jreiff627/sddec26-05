/* USB COMMUNICATION */
function setDropdownByText(selectEl, text) {
  for (let option of selectEl.options) {
    if (option.text === text) {
      selectEl.value = option.value;
      return;
    }
  }
  console.warn("No matching option for:", text, "in", selectEl.id);
}

function populateSettings(data) {
  if (!data) return;
  document.querySelectorAll("[data-setting]").forEach(el => {
    const key = el.dataset.setting;
    if (data[key] !== undefined) {
      if (el.tagName === "SELECT") {
        setDropdownByText(el, String(data[key]));
      } else if (el.type === "checkbox") {
        el.checked = data[key] === true || data[key] === "True" || data[key] === "true";
      } else {
        el.value = String(data[key]);
      }
    }
  });
}

// Debounce helper - waits until user stops firing events for `delay` ms
function debounce(fn, delay) {
  let timer = null;
  return function (...args) {
    clearTimeout(timer);
    timer = setTimeout(() => fn.apply(this, args), delay);
  };
}

function attachUpdateListeners() {
  const fields = document.querySelectorAll("[data-setting]");

  fields.forEach(el => {
    const debouncedUpdate = debounce(sendUpdate, 300); // 300ms after last change

    el.addEventListener("change", () => {
      debouncedUpdate(el);
    })
  });
}

async function sendUpdate(element) {
  const settingKey = element.dataset.setting;
  var newValue = element.value;

  if (element.type === "checkbox") {
    newValue = element.checked ? "1" : "0";
  }

  if (element.dataset.lastValue === newValue) return;
  element.dataset.lastValue = newValue;

  // debounce handles the throttling
  console.log("Updating:", settingKey, "=", newValue);
  const response = await window.backendAPI.updateValue(settingKey, newValue);

  if (response && response.ERROR) {
    showError(response.ERROR);
    return;
  }

  console.log("Update response:", response);
}

async function refreshBackendStatus() {
  if (!window.backendAPI) {
    console.error("Backend API not available!");
    return;
  }

  const data = await window.backendAPI.populateAll("GetConfigPageData");
  if (!data) return;

  if (data.ERROR) {
    showError(data.ERROR);
    return;
  }

  populateSettings(data.VoltagePageValues);
}

// Initialize page once DOM is loaded
document.addEventListener("DOMContentLoaded", () => {
  refreshBackendStatus();
  attachUpdateListeners();
});
