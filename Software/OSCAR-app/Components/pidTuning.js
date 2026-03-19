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

    const sliders = document.querySelectorAll('.range-control input[type="range"]');

    sliders.forEach(slider => {
        const valueEl = slider.parentElement.querySelector('.range-value');
        if (!valueEl) return;

        valueEl.textContent = slider.value;
        slider.addEventListener('input', () => {
            valueEl.textContent = slider.value;
        });
    });
};
