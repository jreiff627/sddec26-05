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

window.onload = function () {

    const buttons = document.querySelectorAll(".tab button");

    buttons.forEach(button => {
        button.addEventListener("click", function () {
            openTab(button.dataset.tab, button);
        });
    });

    // open first tab by default
    if (buttons.length > 0) {
        openTab(buttons[0].dataset.tab, buttons[0]);
    }

    // Add event listeners to all range sliders to update their value display
    const sliders = document.querySelectorAll('.range-control input[type="range"]');

    sliders.forEach(slider => {
        const valueEl = slider.parentElement.querySelector('.range-value');
        if (!valueEl) return;

        valueEl.textContent = slider.value;
        slider.addEventListener('input', () => {
            valueEl.textContent = slider.value;
        });
    });

    // Add event listeners to MaxRate inputs to update their Max Vel display
    const maxRateInputs = document.querySelectorAll('input[id*="MaxRate"]');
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

    // Disable gyro slider when EnableGyroLowpass1 is unchecked
    const enableGyroLowpass1 = document.getElementById('enableGyroLowpass1');
    const gyroSlider = document.querySelector('input[data-setting="GyroFilterMultiplier"]');
    if (enableGyroLowpass1 && gyroSlider) {
        gyroSlider.disabled = !enableGyroLowpass1.checked;
        enableGyroLowpass1.addEventListener('change', () => {
            gyroSlider.disabled = !enableGyroLowpass1.checked;
        });
    }
};
