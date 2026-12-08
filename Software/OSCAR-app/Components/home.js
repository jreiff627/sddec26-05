//#region Config Settings Populate & Update

/**
 * Sets a <select> element's value by matching against option display text
 *  rather than option value
 * @param {HTMLSelectElement} selectEl - The dropdown to update
 * @param {string} text - The visible option text to select
 */
function setDropdownByText(selectEl, text) {
  for (let option of selectEl.options) {
    if (option.text === text) {
      selectEl.value = option.value;
      return;
    }
  }
  console.warn("No matching option for:", text, "in", selectEl.id);
}

/**
 * Populates all [data-setting] form fields with values from backend.
 *  Selects are matched by display text, checkboxes by boolean/string value.
 * @param {Object} data - Key/value map of setting names to current values
 */
function populateSettings(data) {
    if (!data) return;

    document.querySelectorAll("[data-setting]").forEach(el => {
        const key = el.dataset.setting;

        if (data[key] === undefined) return;
        if (el.dataset.group && (el.type === "text" || el.type === "number") &&
            !isConfigurationSettingCached(el)) return;

        if (el.tagName === "SELECT") {
            setDropdownByText(el, String(data[key]));

        } else if (el.type === "checkbox") {
            el.checked = data[key] === true ||
                         data[key] === "True" ||
                         data[key] === "true";

        } else if (el.tagName === "SPAN") {
            if (key === "FirmwareVersion") {
                el.textContent = Number(data[key]).toFixed(2);
            } else {
                el.textContent = String(data[key]);
            }

        } else {
            el.value = String(data[key]);
        }

        el.dataset.lastValue = String(data[key]);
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

/**
 * Attaches a debounced change listener to every data-setting field
 */
function attachUpdateListeners() {
  const fields = document.querySelectorAll("[data-setting]");

  fields.forEach(el => {
    const debouncedUpdate = debounce(sendUpdate, 300); // 300ms after last change

    el.addEventListener("change", () => {
      debouncedUpdate(el);
    })
  });
}

/**
 * Sends an updated field value to the backend. Skips call if the value
 *  has not changed since last send.
 * @param {HTMLElement} element - The changed data-setting element
 */
async function sendUpdate(element) {
    const settingKey = element.dataset.setting;
    const command = element.dataset.cmd || settingKey;

    let newValue = element.value;

    if (element.type === "checkbox") {
        newValue = element.checked ? "1" : "0";
    }

    if (element.dataset.lastValue === newValue) return;

    element.dataset.lastValue = newValue;

    console.log("Updating:", command, "=", newValue);

    const response = await window.backendAPI.updateValue(command, newValue);

    if (response && response.ERROR) {
        showError(response.ERROR);
        return;
    }

    console.log("Update response:", response);
}

/**
 * Fetches current config state from backend and populates the page's
 *  [data-setting] fields. Displays an error modal if the backend is
 *  unavailable or returns an error.
 */
async function refreshBackendStatus() {
  if (!window.backendAPI) {
    console.error("Backend API not available!");
    return;
  }

  await restoreCachedConfiguration();
  const data = await window.backendAPI.populateAll("GetHomePageData");
  if (!data){
    showError();
    return;
  }

  if (data.ERROR) {
    showError(data.ERROR);
    return;
  }

  populateSettings(data.HomePageValues);
  await seedUncachedSettings(data.HomePageValues); 
  await restoreCachedConfiguration();
}

//#endregion


//#region Carousel

let currentSlideIndex = 0;

function moveCarousel(n) {
  showSlide(currentSlideIndex += n);
}

function currentSlide(n) {
  showSlide(currentSlideIndex = n);
}

function showSlide(n) {
  const slides = document.querySelectorAll('.carousel-slide');
  const indicators = document.querySelectorAll('.indicator');

  // Wrap around
  if (n >= slides.length) {
    currentSlideIndex = 0;
  } else if (n < 0) {
    currentSlideIndex = slides.length - 1;
  }

  // Hide all slides
  slides.forEach(slide => slide.classList.remove('active'));
  indicators.forEach(ind => ind.classList.remove('active'));

  // Show current slide
  slides[currentSlideIndex].classList.add('active');
  indicators[currentSlideIndex].classList.add('active');
}

//#endregion


//#region Initialization

// Add event listeners after DOM is loaded
document.addEventListener("DOMContentLoaded", async () => {
  // Carousel button listeners
  document.querySelector('.carousel-btn.prev').addEventListener('click', () => moveCarousel(-1));
  document.querySelector('.carousel-btn.next').addEventListener('click', () => moveCarousel(1));

  // Carousel indicator listeners
  document.querySelectorAll('.indicator').forEach(indicator => {
    indicator.addEventListener('click', (e) => {
      const slideNum = parseInt(e.target.dataset.slide);
      currentSlide(slideNum);
    });
  });

  if (!window.backendAPI) {
    console.error("Backend API not available!");
    return;
  }

  console.log("Verifying COM port...");
  const result = await window.backendAPI.populateAll("GetConnection");

  if (result && result != "{ \"ERROR\": \"No COM Port detected. Consider reconnecting device\" }") {
    console.log("Device connected successfully");
  } else {
    console.warn("Device not found or connection failed");
  }

  // Config settings: populate fields from backend and wire up change listeners
  refreshBackendStatus();
  attachUpdateListeners();
});

//#endregion