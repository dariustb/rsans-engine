<script lang="ts">
  import { invoke } from "@tauri-apps/api/core";

  const version = invoke<string>("app_version");
</script>

<main class="flex min-h-screen flex-col items-center justify-center gap-2 bg-white text-slate-900">
  <h1 class="text-4xl font-bold tracking-tight">RSANS</h1>
  <p class="text-sm text-slate-500">
    {#await version}
      Connecting to the backend...
    {:then value}
      Desktop app v{value}
    {:catch error}
      <span class="text-red-600">Backend unavailable: {error}</span>
    {/await}
  </p>
</main>
