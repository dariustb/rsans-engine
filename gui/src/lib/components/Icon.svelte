<script lang="ts">
  const PATHS = {
    play: "M5 3.5v9l8-4.5z",
    pause: "M4.5 3h2.6v10H4.5zM8.9 3h2.6v10H8.9z",
    stop: "M4 4h8v8H4z",
    check: "M3.2 8.4 6.4 11.6 12.8 4.6",
    alert: "M8 3v6M8 11.6v1.2",
    chevron: "M6 3.5 10.5 8 6 12.5",
    arrow: "M3 8h9M8.5 4.5 12 8l-3.5 3.5",
    plus: "M8 3.5v9M3.5 8h9",
    minus: "M3.5 8h9",
    close: "M4 4l8 8M12 4l-8 8",
    "align-left": "M2.5 4h11M2.5 8h7M2.5 12h9",
    "align-center": "M2.5 4h11M4.5 8h7M3.5 12h9",
  } as const;

  // Sizes are in pixels at the app's original 13px text, and scale with the text
  let { name, size = 14 }: { name: keyof typeof PATHS; size?: number } = $props();
  const length = $derived(`${size / 13}rem`);
  const filled = $derived(name === "play" || name === "pause" || name === "stop");
</script>

<svg
  style:width={length}
  style:height={length}
  viewBox="0 0 16 16"
  aria-hidden="true"
  fill={filled ? "currentColor" : "none"}
  stroke={filled ? "none" : "currentColor"}
  stroke-width="1.7"
  stroke-linecap="round"
  stroke-linejoin="round"
>
  <path d={PATHS[name]} />
</svg>
