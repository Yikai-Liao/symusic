import DefaultTheme from 'vitepress/theme'
import type { Theme } from 'vitepress'
import TrackBanner from './components/TrackBanner.vue'
import DetailBox from './components/DetailBox.vue'
import TabGroup from './components/TabGroup.vue'
import SystemSvg from './components/SystemSvg.vue'
import ModuleIndex from './components/ModuleIndex.vue'
import SideBySide from './components/SideBySide.vue'
import CmakeFlow from './components/CmakeFlow.vue'
import NoteLayoutSvg from './components/NoteLayoutSvg.vue'
import PyVecSvg from './components/PyVecSvg.vue'
import MinimidiSvg from './components/MinimidiSvg.vue'
import RefCopySvg from './components/RefCopySvg.vue'
import MidiSynthSvg from './components/MidiSynthSvg.vue'
import ClipTimeline from './components/ClipTimeline.vue'
import CliWorkbench from './components/CliWorkbench.vue'
import MigrationExplorer from './components/MigrationExplorer.vue'
import RfcBoard from './components/RfcBoard.vue'
import HeaderExplorer from './components/HeaderExplorer.vue'
import './custom.css'

export default {
  extends: DefaultTheme,
  enhanceApp({ app }) {
    app.component('TrackBanner', TrackBanner)
    app.component('DetailBox', DetailBox)
    app.component('TabGroup', TabGroup)
    app.component('SystemSvg', SystemSvg)
    app.component('ModuleIndex', ModuleIndex)
    app.component('SideBySide', SideBySide)
    app.component('CmakeFlow', CmakeFlow)
    app.component('NoteLayoutSvg', NoteLayoutSvg)
    app.component('PyVecSvg', PyVecSvg)
    app.component('MinimidiSvg', MinimidiSvg)
    app.component('RefCopySvg', RefCopySvg)
    app.component('MidiSynthSvg', MidiSynthSvg)
    app.component('ClipTimeline', ClipTimeline)
    app.component('CliWorkbench', CliWorkbench)
    app.component('MigrationExplorer', MigrationExplorer)
    app.component('RfcBoard', RfcBoard)
    app.component('HeaderExplorer', HeaderExplorer)
  }
} satisfies Theme
