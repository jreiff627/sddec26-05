(() => {
  const root = document.documentElement;
  const api = window.backendAPI;
  let dialog;
  let disclaimerContent;
  let readCheckbox;
  let acceptButton;
  let statusMessage;
  let hasReachedEnd = false;

  document.addEventListener("DOMContentLoaded", initialize, { once: true });

  async function initialize() {
    try {
      if (!api) {
        throw new Error("The application could not verify disclaimer acceptance.");
      }

      if (await api.getDisclaimerAccepted()) {
        root.classList.remove("disclaimer-pending");
        return;
      }
    } catch (error) {
      createDialog();
      showLoadError(error);
      root.classList.remove("disclaimer-pending");
      dialog.querySelector(".disclaimer-scroll").focus();
      return;
    }

    createDialog();
    try {
      await loadDisclaimer();
    } catch (error) {
      showLoadError(error);
    }
    root.classList.remove("disclaimer-pending");
    dialog.querySelector(".disclaimer-scroll").focus();
  }

  function createDialog() {
    const backdrop = document.createElement("div");
    backdrop.className = "disclaimer-backdrop";
    backdrop.innerHTML = `
      <section class="disclaimer-dialog" role="dialog" aria-modal="true"
        aria-labelledby="disclaimer-dialog-title" aria-describedby="disclaimer-dialog-instructions">
        <header class="disclaimer-header">
          <span class="disclaimer-eyebrow">OSCAR Ground Station</span>
          <h1 id="disclaimer-dialog-title">Important notice</h1>
          <p id="disclaimer-dialog-instructions">Please read the full statement below. You must reach the end before you can agree and continue.</p>
        </header>
        <div class="disclaimer-scroll" tabindex="0" aria-label="Disclaimer statement">
          <div class="disclaimer-content" aria-live="polite"></div>
        </div>
        <footer class="disclaimer-footer">
          <p class="disclaimer-status" role="status">Loading the official disclaimer…</p>
          <label class="disclaimer-agreement">
            <input class="disclaimer-checkbox" type="checkbox" disabled>
            <span>I have read and agree to the disclaimer.</span>
          </label>
          <div class="disclaimer-actions">
            <button class="disclaimer-decline" type="button">Decline and exit</button>
            <button class="disclaimer-accept" type="button" disabled>Agree and continue</button>
          </div>
        </footer>
      </section>`;
    document.body.append(backdrop);

    dialog = backdrop.querySelector(".disclaimer-dialog");
    disclaimerContent = backdrop.querySelector(".disclaimer-content");
    readCheckbox = backdrop.querySelector(".disclaimer-checkbox");
    acceptButton = backdrop.querySelector(".disclaimer-accept");
    statusMessage = backdrop.querySelector(".disclaimer-status");
    const scrollRegion = backdrop.querySelector(".disclaimer-scroll");

    scrollRegion.addEventListener("scroll", updateReadState);
    readCheckbox.addEventListener("change", updateAcceptButton);
    acceptButton.addEventListener("click", acceptDisclaimer);
    backdrop.querySelector(".disclaimer-decline").addEventListener("click", declineDisclaimer);
    backdrop.addEventListener("keydown", trapDialogFocus);
  }

  async function loadDisclaimer() {
    if (!api) {
      throw new Error("The application could not load the official disclaimer.");
    }

    const text = await api.getDisclaimerText();
    if (typeof text !== "string" || text.trim() === "") {
      throw new Error("The official disclaimer is empty or unavailable.");
    }

    renderMarkdown(text, disclaimerContent);
    statusMessage.textContent = "Scroll to the end of the statement to enable agreement.";
  }

  function renderMarkdown(markdown, container) {
    let paragraphLines = [];
    let list;

    const flushParagraph = () => {
      if (paragraphLines.length === 0) return;
      const paragraph = document.createElement("p");
      appendInlineMarkdown(paragraph, paragraphLines.join(" "));
      container.append(paragraph);
      paragraphLines = [];
    };

    const closeList = () => {
      list = null;
    };

    for (const line of markdown.replace(/\r\n?/g, "\n").split("\n")) {
      const heading = /^(#{1,6})\s+(.+)$/.exec(line);
      const bullet = /^\s*-\s+(.+)$/.exec(line);
      const quote = /^>\s?(.*)$/.exec(line);

      if (line.trim() === "") {
        flushParagraph();
        closeList();
      } else if (/^---+$/.test(line.trim())) {
        flushParagraph();
        closeList();
        container.append(document.createElement("hr"));
      } else if (heading) {
        flushParagraph();
        closeList();
        const element = document.createElement(`h${Math.min(heading[1].length, 6)}`);
        appendInlineMarkdown(element, heading[2]);
        container.append(element);
      } else if (bullet) {
        flushParagraph();
        if (!list) {
          list = document.createElement("ul");
          container.append(list);
        }
        const item = document.createElement("li");
        appendInlineMarkdown(item, bullet[1]);
        list.append(item);
      } else if (quote) {
        flushParagraph();
        closeList();
        const element = document.createElement("blockquote");
        appendInlineMarkdown(element, quote[1]);
        container.append(element);
      } else {
        closeList();
        paragraphLines.push(line.trim());
      }
    }

    flushParagraph();
  }

  function appendInlineMarkdown(parent, text) {
    const tokenPattern = /\*\*_[^_]+_\*\*|\*\*[^*]+\*\*|\*[^*]+\*|_[^_]+_/g;
    let lastIndex = 0;
    let match;

    while ((match = tokenPattern.exec(text)) !== null) {
      parent.append(document.createTextNode(text.slice(lastIndex, match.index)));
      const token = match[0];
      let element;
      let content;

      if (token.startsWith("**_")) {
        element = document.createElement("strong");
        const emphasis = document.createElement("em");
        emphasis.textContent = token.slice(3, -3);
        element.append(emphasis);
      } else if (token.startsWith("**")) {
        element = document.createElement("strong");
        content = token.slice(2, -2);
        element.textContent = content;
      } else {
        element = document.createElement("em");
        content = token.slice(1, -1);
        element.textContent = content;
      }

      parent.append(element);
      lastIndex = tokenPattern.lastIndex;
    }

    parent.append(document.createTextNode(text.slice(lastIndex)));
  }

  function updateReadState() {
    const scrollRegion = dialog.querySelector(".disclaimer-scroll");
    const atEnd = scrollRegion.scrollTop + scrollRegion.clientHeight >= scrollRegion.scrollHeight - 12;
    if (atEnd && !hasReachedEnd) {
      hasReachedEnd = true;
      readCheckbox.disabled = false;
      statusMessage.textContent = "You’ve reached the end. Confirm that you have read and agree to continue.";
    }
  }

  function updateAcceptButton() {
    acceptButton.disabled = !(hasReachedEnd && readCheckbox.checked);
  }

  async function acceptDisclaimer() {
    if (acceptButton.disabled || !api) return;

    acceptButton.disabled = true;
    statusMessage.textContent = "Saving your agreement for this app session…";
    try {
      await api.acceptDisclaimer();
      root.classList.remove("disclaimer-pending");
      dialog.closest(".disclaimer-backdrop").remove();
    } catch (error) {
      console.error("Could not record disclaimer agreement:", error);
      statusMessage.textContent = `Agreement could not be recorded: ${error.message}`;
      updateAcceptButton();
    }
  }

  async function declineDisclaimer() {
    if (!api) {
      statusMessage.textContent = "The application could not exit automatically. Close the app window to leave.";
      return;
    }

    try {
      await api.declineDisclaimer();
    } catch (error) {
      console.error("Could not exit after disclaimer was declined:", error);
      statusMessage.textContent = `The app could not exit: ${error.message}. You cannot continue without agreeing.`;
    }
  }

  function showLoadError(error) {
    console.error("Could not load the official disclaimer:", error);
    disclaimerContent.replaceChildren();
    statusMessage.textContent = `The required disclaimer could not be loaded: ${error.message}`;

    let retryButton = dialog.querySelector(".disclaimer-retry");
    if (!retryButton) {
      retryButton = document.createElement("button");
      retryButton.className = "disclaimer-retry";
      retryButton.type = "button";
      retryButton.textContent = "Retry loading";
      retryButton.addEventListener("click", async () => {
        retryButton.disabled = true;
        try {
          await loadDisclaimer();
          retryButton.remove();
        } catch (retryError) {
          showLoadError(retryError);
        } finally {
          retryButton.disabled = false;
        }
      });
      dialog.querySelector(".disclaimer-actions").prepend(retryButton);
    }
  }

  function trapDialogFocus(event) {
    if (event.key === "Escape") {
      event.preventDefault();
      return;
    }
    if (event.key !== "Tab") return;

    const focusable = [...dialog.querySelectorAll("button:not(:disabled), input:not(:disabled)")];
    if (focusable.length === 0) {
      event.preventDefault();
      return;
    }

    const first = focusable[0];
    const last = focusable[focusable.length - 1];
    const activeIndex = focusable.indexOf(document.activeElement);
    if (event.shiftKey && activeIndex <= 0) {
      event.preventDefault();
      last.focus();
    } else if (!event.shiftKey && (activeIndex === focusable.length - 1 || activeIndex === -1)) {
      event.preventDefault();
      first.focus();
    }
  }
})();
