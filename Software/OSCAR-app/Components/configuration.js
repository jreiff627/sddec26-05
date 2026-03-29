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

