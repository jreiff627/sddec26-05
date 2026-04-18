//Reference to DOM elements. Initialized on DOMContentLoaded
let modal = null;
let messageEl = null;
let closeBtn = null;

/**
 * Initializes the error modal by caching DOM element references and
 * attaching event listeners for closing the modal.
 * Called automatically on DOMContentLoaded, or lazily on first showError() call.
 */
function initErrorModal() {
  //Cache references to the modal and the inner elements of it
  modal = document.getElementById("errorModal");
  messageEl = document.getElementById("errorMessage");
  closeBtn = document.querySelector("#errorModal .close");

  //Exit/Quit function if the modal is not on the current page
  if (!modal) {
    console.warn("Error modal not found in page");
    return;
  }

  //Close the modaal when the close button is hit
  closeBtn.onclick = () => {
    modal.style.display = "none";
  };

  //Close the modal when clicking outside the modal box
  window.addEventListener("click", (event) => {
    if (event.target === modal) {
      modal.style.display = "none";
    }
  });
}

/**
 * Displays the error modal with the given message.
 * @param {string} message - The error message to display 
 */
function showError(message) {
  //Lazily initiates in case showError gets called before
    //DOMContentLoaded triggers
  if (!modal) initErrorModal();

  if (messageEl) {
    messageEl.textContent = message;
  }

  modal.style.display = "flex";
}

/**
 * Hides the error modal is currenty visiible
 */
function hideError() {
  if (modal) {
    modal.style.display = "none";
  }
}

// expose globally for renderer scripts
window.showError = showError;
window.hideError = hideError;

//Starts initialization for modal once DOM is fully loaded
document.addEventListener("DOMContentLoaded", initErrorModal);