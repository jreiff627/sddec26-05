let modal = null;
let messageEl = null;
let closeBtn = null;

function initErrorModal() {
  modal = document.getElementById("errorModal");
  messageEl = document.getElementById("errorMessage");
  closeBtn = document.querySelector("#errorModal .close");

  if (!modal) {
    console.warn("Error modal not found in page");
    return;
  }

  closeBtn.onclick = () => {
    modal.style.display = "none";
  };

  window.addEventListener("click", (event) => {
    if (event.target === modal) {
      modal.style.display = "none";
    }
  });
}

function showError(message) {
  if (!modal) initErrorModal();

  if (messageEl) {
    messageEl.textContent = message;
  }

  modal.style.display = "flex";
}

function hideError() {
  if (modal) {
    modal.style.display = "none";
  }
}

// expose globally for renderer scripts
window.showError = showError;
window.hideError = hideError;

document.addEventListener("DOMContentLoaded", initErrorModal);