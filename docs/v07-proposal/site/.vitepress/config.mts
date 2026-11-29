import { defineConfig } from 'vitepress'

export default defineConfig({
  title: 'symusic 0.7',
  titleTemplate: ':title · symusic 0.7 Proposal',
  description: 'symusic 0.7 Design Proposal',
  cleanUrls: false,
  lastUpdated: false,
  themeConfig: {
    siteTitle: 'symusic 0.7',
    search: {
      provider: 'local'
    }
  },
  locales: {
    root: {
      label: 'English',
      lang: 'en-US',
      description: 'symusic 0.7 Design Proposal',
      themeConfig: {
        nav: [
          { text: 'Overview', link: '/' },
          { text: 'Headers & Spec', link: '/headers.html' },
          { text: 'Design', link: '/cpp.html' },
          { text: 'Migration', link: '/migration.html' },
          { text: 'RFC #136', link: '/rfc.html' }
        ],
        sidebar: [
          {
            text: 'Proposal',
            items: [
              { text: 'Overview', link: '/' },
              { text: 'Headers & Spec', link: '/headers.html' }
            ]
          },
          {
            text: 'Modules',
            items: [
              { text: 'C++ Core', link: '/cpp.html' },
              { text: 'Bindings', link: '/bindings.html' },
              { text: 'pyvec', link: '/pyvec.html' },
              { text: 'minimidi', link: '/minimidi.html' },
              { text: 'CLI (0.7 / 0.8+)', link: '/cli.html' }
            ]
          },
          {
            text: 'Contract & Audit',
            items: [
              { text: 'Shared Rules', link: '/semantics.html' },
              { text: 'Migration (74)', link: '/migration.html' },
              { text: 'RFC #136', link: '/rfc.html' }
            ]
          }
        ],
        outline: false,
        docFooter: { prev: 'Previous', next: 'Next' }
      }
    },
    zh: {
      label: '简体中文',
      lang: 'zh-CN',
      link: '/zh/',
      description: 'symusic 0.7 设计提案',
      themeConfig: {
        nav: [
          { text: '总览', link: '/zh/' },
          { text: '头文件与规范', link: '/zh/headers.html' },
          { text: '模块设计', link: '/zh/cpp.html' },
          { text: '变更对照', link: '/zh/migration.html' },
          { text: 'RFC #136', link: '/zh/rfc.html' }
        ],
        sidebar: [
          {
            text: '提案',
            items: [
              { text: '总览', link: '/zh/' },
              { text: '头文件与规范', link: '/zh/headers.html' }
            ]
          },
          {
            text: '模块设计',
            items: [
              { text: 'C++ Core', link: '/zh/cpp.html' },
              { text: '语言绑定', link: '/zh/bindings.html' },
              { text: 'pyvec', link: '/zh/pyvec.html' },
              { text: 'minimidi', link: '/zh/minimidi.html' },
              { text: 'CLI (0.7 / 0.8+)', link: '/zh/cli.html' }
            ]
          },
          {
            text: '契约与审计',
            items: [
              { text: '共享规则', link: '/zh/semantics.html' },
              { text: '变更对照 (74)', link: '/zh/migration.html' },
              { text: 'RFC #136', link: '/zh/rfc.html' }
            ]
          }
        ],
        outline: false,
        docFooter: { prev: '上一节', next: '下一节' }
      }
    }
  }
})
