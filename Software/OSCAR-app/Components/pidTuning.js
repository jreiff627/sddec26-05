// ----------- SCROLL BEHAVIOR ----------- //
history.scrollRestoration = 'manual';
// Scroll to top on page load
window.addEventListener('load', () => {
    window.scrollTo(0, 0);
});

// ----------- FUNCTIONS ----------- //
function openTab(tabName, clickedButton) {
    let tabcontent = document.getElementsByClassName("tabcontent");
    let tabbuttons = document.querySelectorAll(".tab button");
    for (let i = 0; i < tabcontent.length; i++) {
        tabcontent[i].style.display = "none";
    }
    tabbuttons.forEach(btn => btn.classList.remove("active"));
    document.getElementById(tabName).style.display = "block";
    clickedButton.classList.add("active");
}

// ----------- MAIN ----------- //
window.onload = function () {
    // ----------- TAB BEHAVIOR ----------- //
    const buttons = document.querySelectorAll(".tab button");
    // Attach click listeners
    buttons.forEach(button => {
        button.addEventListener("click", function () {
            const tabName = button.dataset.tab;
            openTab(tabName, button);
            // Save selected tab
            localStorage.setItem("activeTab", tabName);
        });
    });
    // Restore tab after everything is set up
    const savedTab = localStorage.getItem("activeTab");
    // Find matching button
    let activeButton = null;
    if (savedTab) {
        activeButton = document.querySelector(`.tab button[data-tab="${savedTab}"]`);
    }
    // Fallback to first tab if saved tab not found
    if (!activeButton && buttons.length > 0) {
        activeButton = buttons[0];
    }
    // Open the tab
    if (activeButton) {
        openTab(activeButton.dataset.tab, activeButton);
    }

    // ----------- SLIDER BEHAVIOR ----------- //
    const sliders = document.querySelectorAll('.range-control input[type="range"]');
    // Add event listeners to all range sliders to update their value display
    sliders.forEach(slider => {
        const valueEl = slider.parentElement.querySelector('.range-value');
        if (!valueEl) return;

        valueEl.textContent = slider.value;
        slider.addEventListener('input', () => {
            valueEl.textContent = slider.value;
        });
    });

    // ----------- RATEPROFILE MAX RATE / MAX VELOCITY BEHAVIOR ----------- //
    const maxRateInputs = document.querySelectorAll('input[id*="MaxRate"]');
    // Add event listeners to MaxRate inputs to update their Max Vel display
    maxRateInputs.forEach(input => {
        const container = input.parentElement;
        const table = container.parentElement;
        const containers = table.querySelectorAll('.pid-rateprofile-table-container');
        const index = Array.from(containers).indexOf(container);
        if (index % 4 === 1) { // MaxRate is the second container in each row (index 1, 5, 9)
            const maxVelContainer = containers[index + 2];
            const span = maxVelContainer.querySelector('.maxVelValue');
            if (span) {
                span.textContent = input.value;
                input.addEventListener('input', () => {
                    span.textContent = input.value;
                });
            }
        }
    });

    // ----------- GYRO / D TERM LOWPASS FILTER ENABLING BEHAVIOR ----------- //
    const useGyroSlider = document.getElementById('useGyroSlider');
    const gyroSlider = document.querySelector('input[data-setting="GyroFilterMultiplier"]');
    const useDTermSlider = document.getElementById('useDTermSlider');
    const dTermSlider = document.querySelector('input[data-setting="DTermFilterMultiplier"]');
    // Disable gyro slider when useGyroSlider is unchecked
    if (useGyroSlider && gyroSlider) {
        gyroSlider.disabled = !useGyroSlider.checked;
        useGyroSlider.addEventListener('change', () => {
            gyroSlider.disabled = !useGyroSlider.checked;
        });
    }
    // Disable D Term Slider when useDTermSlider is unchecked
    if (useDTermSlider && dTermSlider) {
        dTermSlider.disabled = !useDTermSlider.checked;
        useDTermSlider.addEventListener('change', () => {
            dTermSlider.disabled = !useDTermSlider.checked;
        });
    }
};

// ----------- USB COMMUNICATION ----------- //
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
            } else {
                el.value = String(data[key]);
            }
        }
    });
}

function updateTelemetry(data) {
    if (!data) return;
    document.querySelectorAll("[data-telemetry]").forEach(el => {
        const key = el.dataset.telemetry;
        if (data[key] !== undefined) {
            const value = data[key];
            if (value === true || value === "True" || value === "true") {
                el.textContent = "Yes";
            } else if (value === false || value === "False" || value === "false") {
                el.textContent = "No";
            } else {
                el.textContent = value;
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
    const newValue = element.value;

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

    const data = await window.backendAPI.populateAll("GetInitialValuesPID");
    if (!data) return;

    if (data.ERROR) {
        showError(data.ERROR);
        return;
    }

    populateSettings(data.PIDPageValues);
    updateTelemetry(data.PIDPageValues);
}

document.addEventListener("DOMContentLoaded", () => {
    refreshBackendStatus();
    attachUpdateListeners();
});
