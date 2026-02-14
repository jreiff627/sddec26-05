function populateSettings(data) {
  document.querySelectorAll("[data-setting]").forEach(el => {
    const key = el.dataset.setting;
    if (data[key] !== undefined) {
      el.value = data[key];
    }
  });
}

function updateTelemetry(data) {
  document.querySelectorAll("[data-telemetry]").forEach(el => {
    const key = el.dataset.telemetry;
    if (data[key] !== undefined) {
      el.textContent = data[key];
    }
  });
}
