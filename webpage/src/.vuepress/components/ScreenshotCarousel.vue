<template>
  <v-carousel
    v-if="isMounted"
    :key="carouselKey"
    :class="{ 'featured-carousel': featured }"
    cycle
    show-arrows-on-hover
    height="auto"
  >
    <v-carousel-item v-if="!featured">
      <img src="/screenshots/screenshot.webp" alt="QOwnNotes screenshot" />
      <div class="sheet">
        Edit your notes with markdown highlighting, colored tags and subfolders
      </div>
    </v-carousel-item>
    <v-carousel-item>
      <img
        src="/screenshots/screenshot-note-embeds.webp"
        alt="A whole note and a heading section embedded in the QOwnNotes Markdown preview"
      />
      <div class="sheet">
        Embed an entire note or just one section in the Markdown preview
      </div>
    </v-carousel-item>
    <v-carousel-item>
      <img
        src="/screenshots/screenshot-latex-math.webp"
        alt="Highlighted LaTeX source next to rendered equations"
      />
      <div class="sheet">
        Write LaTeX with syntax highlighting and see formulas rendered offline
      </div>
    </v-carousel-item>
    <template v-if="!featured">
      <v-carousel-item>
        <img src="/screenshots/screenshot-minimal.webp" alt="Minimal view" />
        <div class="sheet">
          Minimal default user interface that can be stripped even more
        </div>
      </v-carousel-item>
      <v-carousel-item>
        <img src="/screenshots/screenshot-vertical.webp" alt="Vertical view" />
        <div class="sheet">
          View your notes in a vertical markdown view by moving the panels
        </div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-note-relations.webp"
          alt="Note relations"
        />
        <div class="sheet">Note relations panel</div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-document-overview.webp"
          alt="Document overview minimap"
        />
        <div class="sheet">
          Navigate long notes with the document overview minimap
        </div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-backlinks.webp"
          alt="Backlinks panel"
        />
        <div class="sheet">
          Discover notes that link to the current note with Backlinks
        </div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-portable-mode.webp"
          alt="Portable mode"
        />
        <div class="sheet">Portable mode for USB sticks</div>
      </v-carousel-item>
      <v-carousel-item>
        <img src="/screenshots/screenshot-1col.webp" alt="One column" />
        <div class="sheet">All panels can be placed wherever you want</div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-darkmode.webp"
          alt="screenshot darkmode"
        />
        <div class="sheet">Dark mode</div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-distraction-free-mode.webp"
          alt="screenshot-distraction-free-mode"
        />
        <div class="sheet">Distraction free mode</div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-encrypted-note-decrypted.webp"
          alt="Note encryption"
        />
        <div class="sheet">Optional AES note encryption (also scriptable)</div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-encrypted-note.webp"
          alt="Encrypted note"
        />
        <div class="sheet">Encrypted notes are still text</div>
      </v-carousel-item>
      <v-carousel-item>
        <img src="/screenshots/screenshot-diff.webp" alt="screenshot diff" />
        <div class="sheet">
          Show the difference between notes when it was changed externally
        </div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-export-print.webp"
          alt="screenshot-export-print"
        />
        <div class="sheet">Note PDF export and printing</div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-freedesktop-theme.webp"
          alt="screenshot-freedesktop-theme"
        />
        <div class="sheet">Icons via Freedesktop theme</div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-other-workspace.webp"
          alt="screenshot-other-workspace"
        />
        <div class="sheet">You can have different workspaces</div>
      </v-carousel-item>
      <v-carousel-item>
        <img src="/screenshots/screenshot-qml.webp" alt="screenshot-qml" />
        <div class="sheet">Scriptable</div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-russian.webp"
          alt="screenshot-russian"
        />
        <div class="sheet">Translated to many languages</div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-search-in-all-notes.webp"
          alt="screenshot-search-in-all-notes"
        />
        <div class="sheet">Search over all notes</div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-search-in-current-note.webp"
          alt="screenshot-search-in-current-note"
        />
        <div class="sheet">Search in the current note</div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-settings-note-folders.webp"
          alt="screenshot-settings-note-folders"
        />
        <div class="sheet">Able to use multiple note folders</div>
      </v-carousel-item>
      <v-carousel-item>
        <img src="/screenshots/screenshot-todo.webp" alt="screenshot-todo" />
        <div class="sheet">Manage your Todo lists via CalDAV</div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-nextcloud-deck.webp"
          alt="Nextcloud Deck cards"
        />
        <div class="sheet">Manage your Nextcloud Deck cards</div>
      </v-carousel-item>
      <v-carousel-item>
        <img src="/screenshots/screenshot-trash.webp" alt="screenshot-trash" />
        <div class="sheet">Manage trashed notes on your Nextcloud server</div>
      </v-carousel-item>
      <v-carousel-item>
        <img
          src="/screenshots/screenshot-versioning.webp"
          alt="screenshot-versioning"
        />
        <div class="sheet">
          Manage your note versions on your Nextcloud server
        </div>
      </v-carousel-item>
    </template>
  </v-carousel>
</template>

<script setup>
import { ref, onMounted, nextTick } from "vue";

defineProps({ featured: Boolean });

const isMounted = ref(false);
const carouselKey = ref(0);

onMounted(() => {
  // Use nextTick to ensure DOM is fully ready
  nextTick(() => {
    // Small delay to ensure Vuetify is fully initialized
    setTimeout(() => {
      isMounted.value = true;
      carouselKey.value = Date.now(); // Unique key to force re-render
    }, 100);
  });
});
</script>

<style scoped>
.v-carousel {
  margin: 2rem 0;
}

.v-carousel img {
  width: 100%;
  height: auto;
  aspect-ratio: 4 / 3;
  object-fit: contain;
  display: block;
}

.featured-carousel img {
  aspect-ratio: 16 / 10;
}

.v-carousel-item {
  padding-bottom: 50px; /* Space for controls */
}

.sheet {
  background: rgba(0, 0, 0, 0.7);
  color: white;
  padding: 0.5rem 1rem;
  /* Reserve the same space for single-line and wrapped captions. */
  min-height: calc(2lh + 1rem);
  display: grid;
  place-items: center;
  text-align: center;
}

@media (max-width: 480px) {
  .sheet {
    min-height: calc(3lh + 1rem);
  }
}

/* Ensure carousel controls don't overlap with text */
:deep(.v-carousel__controls) {
  background: rgba(0, 0, 0, 0.3);
  padding: 0.5rem;
  position: absolute;
  bottom: 0;
  left: 0;
  right: 0;
  z-index: 2;
}
</style>
