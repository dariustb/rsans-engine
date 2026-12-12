// @ts-check
import { defineConfig } from 'astro/config';
import starlight from '@astrojs/starlight';

// https://astro.build/config
export default defineConfig({
	integrations: [
		starlight({
			title: 'RSANS',
			description: 'Turn a song into a karaoke-style lyric video, offline.',
			social: [{ icon: 'github', label: 'GitHub', href: 'https://github.com/dariustb/rsans' }],
			sidebar: [
				{
					label: 'Getting started',
					items: [
						{ label: 'What is RSANS?', slug: 'start/overview' },
						{ label: 'Installation', slug: 'start/installation' },
						{ label: 'Your first video', slug: 'start/first-video' },
					],
				},
				{
					label: 'Using the app',
					items: [
						{ label: 'The workspace', slug: 'guides/desktop-app' },
						{ label: 'Editing lyrics and timing', slug: 'guides/lyrics' },
						{ label: 'Whisper models', slug: 'guides/whisper-models' },
					],
				},
				{
					label: 'Reference',
					items: [
						{ label: 'Keyboard shortcuts', slug: 'reference/shortcuts' },
						{ label: 'Command line', slug: 'reference/cli' },
						{ label: 'Limitations', slug: 'reference/limitations' },
					],
				},
			],
		}),
	],
});
