import { defineConfig } from 'vitepress'
import sidebar from './sidebar.json'

// kramdown-compatible heading ids so old #anchors keep working
const slug = (s: string) => s.trim().toLowerCase().replace(/[^a-z0-9 _-]/g, '').replace(/ /g, '-')

export default defineConfig({
  title: 'MSCore Docs',
  description: 'Shared helpers, mod manager and native API for Main Sequence Demo UE4SS mods',
  base: process.env.VP_BASE || '/MSCore/',
  cleanUrls: false,
  srcExclude: ['ISOLATION.md', 'README.md'],
  lastUpdated: false,
  appearance: 'dark',
  markdown: { anchor: { slugify: slug } },
  head: [['meta', { name: 'theme-color', content: '#0f1117' }]],
  themeConfig: {
    nav: [
      { text: 'Home', link: '/' },
      { text: 'Players', link: '/players' },
      { text: 'Mod authors', link: '/mod-authors' },
      { text: 'Quick reference', link: '/quick-reference' },
      { text: 'GitHub', link: 'https://github.com/xxalex3xx97/MSCore' },
      { text: 'Releases', link: 'https://github.com/xxalex3xx97/MSCore/releases' },
    ],
    sidebar,
    search: { provider: 'local' },
    outline: { level: [2, 3], label: 'On this page' },
    footer: { message: 'MSCore documentation', copyright: '<a href="https://github.com/xxalex3xx97/MSCore">GitHub</a>' },
    docFooter: { prev: 'Previous', next: 'Next' },
  },
})
